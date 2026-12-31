#include "net/http.h"
#include "clock.h"
#include "net/lines.h"
#include "version.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <curl/curl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

namespace app
{
	static std::atomic<int> lines{1};
	int lineNow() { return lines; }
	void cutLine() { lines++; }
	bool Request::cut() const { return line && line != lines; }

	void httpInit() { curl_global_init(CURL_GLOBAL_DEFAULT); }

	const char* caBundle()
	{
		static const char* const path = []() -> const char* {
			for (const char* p : {"/etc/ssl/certs/ca-certificates.crt", "/etc/ssl/cert.pem"})
				if (access(p, R_OK) == 0) return p;
			return nullptr;
		}();
		return path;
	}

	std::string server(const char* real)
	{
#ifdef APP_TEST_HOOKS
		if (const char* e = getenv("APP_TEST_API")) return e;
#endif
		return real;
	}

	namespace
	{
		constexpr size_t MOST = 4u << 20;	// of an answer: far more than any of these is
		constexpr size_t MOST_REFUSAL = 64u << 10;

		size_t onBody(char* p, size_t sz, size_t n, void* u)
		{
			std::string& out = *(std::string*)u;
			if (out.size() + sz * n > MOST) return 0;
			out.append(p, sz * n);
			return sz * n;
		}
		struct Going { const std::atomic<bool>* abort; const Request& q; };
		int onProgress(void* u, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
		{
			const Going& g = *(const Going*)u;
			return (g.abort && *g.abort) || g.q.cut() ? 1 : 0;
		}

		// Linux asks nine times by default, over a minute after the first: a dead Wi-Fi has to be seen sooner
		int onSocket(void*, curl_socket_t fd, curlsocktype)
		{
			const int on = 1, idle = 10, every = 5, times = 3;
			setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &on, sizeof on);
			setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof idle);
			setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &every, sizeof every);
			setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &times, sizeof times);
			return CURL_SOCKOPT_OK;
		}

		struct Live
		{
			const std::atomic<bool>* abort;
			const std::function<void()>& opened;
			const std::function<void(std::string_view)>& line;
			int idleMs, headerMs;
			int64_t heard = 0;	// when the last byte came; before the headers: when it was asked
			long status = 0;
			bool head = false;	// the headers are all here
			Lines lines;
			std::string refusal;
			enum { No, Stopped, Idle, NoHeaders, Long } gaveUp = No;
		};
		// (the status counts from here on, not from the first byte of the body: a seek has none for ten seconds, or ever)
		size_t onHeader(char* p, size_t sz, size_t n, void* u)
		{
			Live& l = *(Live*)u;
			const std::string_view s(p, sz * n);
			l.heard = bootMs();
			if (s.compare(0, 5, "HTTP/") == 0)
			{
				const size_t sp = s.find(' ');
				l.status = sp == s.npos ? 0 : atol(std::string(s.substr(sp + 1, 3)).c_str());
			}
			else if ((s == "\r\n" || s == "\n") && l.status >= 200 && !l.head)
			{
				l.head = true;
				if (l.status == 200) l.opened();
			}
			return sz * n;
		}
		size_t onStream(char* p, size_t sz, size_t n, void* u)
		{
			Live& l = *(Live*)u;
			l.heard = bootMs();
			if (l.abort && *l.abort) { l.gaveUp = Live::Stopped; return 0; }
			if (l.status != 200)
			{
				if (l.refusal.size() < MOST_REFUSAL) l.refusal.append(p, std::min(sz * n, MOST_REFUSAL - l.refusal.size()));
				return sz * n;
			}
			if (!l.lines.feed(p, sz * n, l.line)) { l.gaveUp = Live::Long; return 0; }
			return sz * n;
		}
		// (curl calls this about once a second when nothing comes)
		int onWait(void* u, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
		{
			Live& l = *(Live*)u;
			const int64_t quiet = bootMs() - l.heard;
			if (l.abort && *l.abort) l.gaveUp = Live::Stopped;
			else if (!l.head && quiet > l.headerMs) l.gaveUp = Live::NoHeaders;
			// (an error's page that never ends is given up too)
			else if (l.head && (l.idleMs || l.status != 200) && quiet > (l.status == 200 ? l.idleMs : l.headerMs)) l.gaveUp = Live::Idle;
			return l.gaveUp != Live::No;
		}
	}

	struct Http::Slist
	{
		curl_slist* all = nullptr;
		~Slist() { curl_slist_free_all(all); }
	};

	Http::~Http() { if (h) curl_easy_cleanup(h); }

	void Http::forget() { if (h) curl_easy_cleanup(h); h = nullptr; }

	bool Http::prepare(const Request& r, char* err, Slist& list)
	{
		if (!h) h = curl_easy_init();
		if (!h) return false;
		curl_easy_reset(h);	// (the connection is kept)
		// (never "user:" or "as:" in it: the server would take what follows for an account)
		static const std::string agent = std::string(APP) + "/" + VERSION + (*REPOSITORY ? std::string(" (+https://github.com/") + REPOSITORY + ")" : "");
		curl_easy_setopt(h, CURLOPT_URL, r.url.c_str());
		curl_easy_setopt(h, CURLOPT_USERAGENT, agent.c_str());
		curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "https");
#ifdef APP_TEST_HOOKS
		if (getenv("APP_TEST_API")) curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "https,http");
#endif
		curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L);
		curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
		curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 8L);
		curl_easy_setopt(h, CURLOPT_ERRORBUFFER, err);
		curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
		if (caBundle()) curl_easy_setopt(h, CURLOPT_CAINFO, caBundle());
		for (auto& s : r.headers) list.all = curl_slist_append(list.all, s.c_str());
		if (list.all) curl_easy_setopt(h, CURLOPT_HTTPHEADER, list.all);
		if (r.method == "POST")
		{
			curl_easy_setopt(h, CURLOPT_POSTFIELDS, r.body.c_str());
			curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE, (long)r.body.size());
		}
		else if (r.method != "GET") curl_easy_setopt(h, CURLOPT_CUSTOMREQUEST, r.method.c_str());
		return true;
	}

	HttpResult Http::send(const Request& q)
	{
		HttpResult r;
		char err[CURL_ERROR_SIZE] = "";
		Slist list;
		if (q.cut()) { r.error = "cut"; return r; }
		if (!prepare(q, err, list)) { r.error = "curl"; return r; }
		const Going going{abort, q};
		curl_easy_setopt(h, CURLOPT_ACCEPT_ENCODING, "");
		curl_easy_setopt(h, CURLOPT_TIMEOUT_MS, (long)q.timeoutMs);
		if (q.once) curl_easy_setopt(h, CURLOPT_FRESH_CONNECT, 1L);
		curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onBody);
		curl_easy_setopt(h, CURLOPT_WRITEDATA, &r.body);
		curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, onProgress);
		curl_easy_setopt(h, CURLOPT_XFERINFODATA, (void*)&going);
		const CURLcode c = curl_easy_perform(h);
		if (c == CURLE_OK) curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &r.status);
		else r.error = err[0] ? err : curl_easy_strerror(c);
		r.certificate = c == CURLE_PEER_FAILED_VERIFICATION;
		curl_easy_reset(h);	// (err, the list and the body are about to go)
		return r;
	}

	HttpResult Http::download(const std::string& url, long long from, const std::function<bool(const char*, size_t)>& take)
	{
		HttpResult r;
		char err[CURL_ERROR_SIZE] = "";
		Slist list;
		Request q;
		q.url = url;
		if (!prepare(q, err, list)) { r.error = "curl"; return r; }
		const Going going{abort, q};
		curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
		curl_easy_setopt(h, CURLOPT_REDIR_PROTOCOLS_STR, "https");
		curl_easy_setopt(h, CURLOPT_MAXREDIRS, 4L);
		curl_easy_setopt(h, CURLOPT_FAILONERROR, 1L);
		curl_easy_setopt(h, CURLOPT_RESUME_FROM_LARGE, (curl_off_t)from);
		curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 500L);
		curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, 10L);
		curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, +[](char* p, size_t sz, size_t n, void* u) -> size_t { return (*(const std::function<bool(const char*, size_t)>*)u)(p, sz * n) ? sz * n : 0; });
		curl_easy_setopt(h, CURLOPT_WRITEDATA, (void*)&take);
		curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, onProgress);
		curl_easy_setopt(h, CURLOPT_XFERINFODATA, (void*)&going);
		const CURLcode c = curl_easy_perform(h);
		if (c == CURLE_OK) curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &r.status);
		else r.error = err[0] ? err : curl_easy_strerror(c);
		curl_easy_reset(h);
		return r;
	}

	StreamResult Http::stream(const Request& q, int idleMs, const std::function<void()>& opened, const std::function<void(std::string_view)>& line)
	{
		StreamResult r;
		char err[CURL_ERROR_SIZE] = "";
		Slist list;
		if (!prepare(q, err, list)) { r.error = "curl"; return r; }
		Live l{abort, opened, line, idleMs, q.timeoutMs, 0, 0, false, {}, {}, Live::No};
		l.heard = bootMs();
		// a connection of its own, closed with the stream: that's how the server hears that nobody listens any more
		curl_easy_setopt(h, CURLOPT_HTTP_VERSION, (long)CURL_HTTP_VERSION_1_1);
		curl_easy_setopt(h, CURLOPT_FRESH_CONNECT, 1L);
		curl_easy_setopt(h, CURLOPT_FORBID_REUSE, 1L);
		curl_easy_setopt(h, CURLOPT_SOCKOPTFUNCTION, onSocket);
		curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, onHeader);
		curl_easy_setopt(h, CURLOPT_HEADERDATA, &l);
		curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onStream);
		curl_easy_setopt(h, CURLOPT_WRITEDATA, &l);
		curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, onWait);
		curl_easy_setopt(h, CURLOPT_XFERINFODATA, &l);
		const CURLcode c = curl_easy_perform(h);
		r.status = l.status;
		curl_off_t took = 0;
		curl_easy_getinfo(h, CURLINFO_CONNECT_TIME_T, &took);
		r.reached = took > 0;
		r.certificate = c == CURLE_PEER_FAILED_VERIFICATION;
		if (l.gaveUp == Live::Stopped || stopped()) r.end = StreamResult::Stopped;
		else if (l.head && l.status != 200) { r.end = StreamResult::Refused; r.body = std::move(l.refusal); }
		else if (l.gaveUp == Live::Idle) { r.end = StreamResult::Idle; r.error = "nothing for " + std::to_string(idleMs / 1000) + " s"; }
		else if (l.gaveUp == Live::NoHeaders) r.error = "no answer";
		else if (l.gaveUp == Live::Long) r.error = "a line without an end";
		else if (c == CURLE_OK && l.head) r.end = StreamResult::Closed;
		else r.error = err[0] ? err : curl_easy_strerror(c);
		curl_easy_reset(h);
		return r;
	}
}
