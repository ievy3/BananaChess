#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

typedef void CURL;

namespace app
{
	struct Request
	{
		std::string method = "GET", url, body;
		std::vector<std::string> headers;
		int timeoutMs = 10000;	// for all of it (a stream: till its headers are there)
		bool once = false;	// on a connection of its own: where a kept one breaks, curl sends the request again without a word
		int line = 0;	// lineNow() when it was asked for: it ends unanswered, or is never sent, once that line has been cut. 0: it goes on
		bool cut() const;
	};
	// After a sleep or on another Wi-Fi nothing that's under way is answered any more, and what waits behind it would come late
	int lineNow();
	void cutLine();
	struct HttpResult
	{
		long status = 0;	// 0: no answer (error says why)
		std::string body, error;
		bool certificate = false;	// the server's wasn't accepted: with a handheld's clock not set yet, none is
		bool ok() const { return status >= 200 && status < 300; }
	};
	struct StreamResult
	{
		// Closed: the server ended it. Stopped: we did. Idle: nothing came for too long. Refused: not a 200, body says why
		enum End { Closed, Stopped, Idle, Refused, Network } end = Network;
		long status = 0;
		std::string body, error;
		bool certificate = false;
		bool reached = true;	// false: there was never a connection, so the server knows nothing of it
	};

	// One connection's worth of HTTPS over BananaOS's own libcurl. Blocking, so only for a worker thread, one Http per
	// thread (a handle isn't shared) and kept, so the TLS connection is used again. Certificates are always checked, and a
	// redirect is never followed (but for a download's, which has no token): it goes to the address asked for and nowhere else.
	class Http
	{
	public:
		explicit Http(const std::atomic<bool>* abort = nullptr) : abort(abort) {}
		~Http();
		Http(const Http&) = delete;
		Http& operator=(const Http&) = delete;

		void forget();	// the kept connection: after a sleep, or on another Wi-Fi, it only looks alive
		HttpResult send(const Request& r);	// GET, POST, DELETE
		// A file from a public place, from that byte on: redirects are followed (to https alone), nothing of the account's goes
		// along. take: false ends it
		HttpResult download(const std::string& url, long long from, const std::function<bool(const char*, size_t)>& take);
		// An answer that stays open, line by line as it comes. idleMs: given up when not even a blank line has come for that
		// long; 0: only a dead connection ends it (TCP keepalive, some 25 s). opened: it's a 200, nothing need have come yet
		StreamResult stream(const Request& r, int idleMs, const std::function<void()>& opened, const std::function<void(std::string_view)>& line);
		bool stopped() const { return abort && *abort; }

	private:
		struct Slist;
		bool prepare(const Request& r, char* err, Slist& list);
		CURL* h = nullptr;
		const std::atomic<bool>* abort;	// set: the transfer ends within a second
	};

	void httpInit();	// once, before any thread
	const char* caBundle();	// the system's certificates, nullptr: libcurl's own default
	// "https://lichess.org" as it is. Only in a build for this computer's tests (never the handheld's), APP_TEST_API puts a
	// stand-in server in its place
	std::string server(const char* real);
}
