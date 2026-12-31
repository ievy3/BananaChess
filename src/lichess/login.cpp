#include "lichess/login.h"
#include "lang.h"
#include "version.h"
#include <cstdlib>
#include <fstream>
#include <sys/random.h>

namespace app
{
	static std::string shortSecret()	// eight of 31 signs that can't be taken for one another
	{
		static const char set[] = "23456789abcdefghjkmnpqrstuvwxyz";
		std::string s;
		while (s.size() < 8)
		{
			unsigned char b;
			if (getrandom(&b, 1, 0) != 1) return "";
			if (b < 31 * 8) s += set[b % 31];
		}
		return s;
	}

	bool Login::open(const std::string& address, int64_t now)
	{
		web.close();
		where = address;
		secret = shortSecret();
		verifier = randomText(48);
		state = randomText(24);
		code.clear();
		refusal.reset();
		seen = taken = tooLate = false;
		openedAt = now;
		if (secret.empty() || verifier.empty() || state.empty() || !web.open(address)) return false;
#ifdef APP_TEST_HOOKS
		if (const char* f = getenv("APP_TEST_LOGIN")) std::ofstream(f) << url() << "\n";
#endif
		return true;
	}

	std::string Login::url() const { return isOpen() ? "http://" + web.host() + "/" + secret : ""; }

	void Login::poll(int64_t now)
	{
		web.poll(now, [this](const WebRequest& r) { return answer(r); });
		if (isOpen() && now - openedAt >= LIMIT) { tooLate = true; close(); }
	}

	std::optional<Permit> Login::take()
	{
		if (code.empty() || taken) return {};
		taken = true;
		return Permit{code, verifier, url() + "/cb"};
	}

	WebReply Login::page(const char* head, const char* text) const
	{
		WebReply r;
		r.body = "<!doctype html><meta charset=utf-8><meta name=viewport content=\"width=device-width,initial-scale=1\"><title>" + htmlText(APP) + "</title>"
			"<style>:root{color-scheme:light dark}body{font:1.2em/1.6 system-ui,sans-serif;margin:20vh auto 0;max-width:22em;padding:0 1.2em;text-align:center}</style>"
			"<h1>" + htmlText(head) + "</h1><p>" + htmlText(text);
		return r;
	}

	WebReply Login::answer(const WebRequest& r)
	{
		WebReply none;
		none.status = 404;
		// (another site's page that has found its way to this address has another host's name on its requests)
		if (r.host != web.host() || r.path.compare(0, 1 + secret.size(), "/" + secret) != 0) return none;
		const std::string rest = r.path.substr(1 + secret.size());
		const std::string back = url() + "/cb";
		WebReply go;
		go.status = 303;
		if (rest.empty() || rest == "/")
		{
			if (r.method == "GET") seen = true;
			go.location = server("https://lichess.org") + "/oauth?response_type=code&client_id=" + urlEncode(APP_ID) + "&redirect_uri=" + urlEncode(back)
				+ "&code_challenge_method=S256&code_challenge=" + challenge(verifier) + "&scope=" + urlEncode(SCOPE) + "&state=" + state;
			return go;
		}
		if (rest == "/done") return refusal ? page(tr("Not signed in"), tr("Scan the new code on the handheld to try again."))
			: page(tr("Look at the handheld"), tr("You can close this page."));
		if (rest != "/cb") return none;
		auto of = [&](const char* k) { auto i = r.query.find(k); return i == r.query.end() ? std::string() : i->second; };
		if (!sameSecret(of("state"), state)) return none;
		go.location = url() + "/done";
		// the first one counts; a page loaded again changes nothing, and a look ahead (HEAD) neither
		if (r.method != "GET" || !code.empty() || refusal) return go;
		if (!of("error").empty()) refusal = of("error").substr(0, 60);
		else if (of("code").empty()) { WebReply bad; bad.status = 400; return bad; }
		else code = of("code");
		return go;
	}
}
