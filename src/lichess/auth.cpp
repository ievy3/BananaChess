#include "lichess/auth.h"
#include "applog.h"
#include "clock.h"
#include "json.h"
#include "lichess/api.h"
#include "lichess/stream.h"
#include "net/address.h"
#include "net/httpd.h"
#include "sha256.h"
#include "version.h"
#include <algorithm>
#include <ctime>
#include <sstream>
#include <sys/random.h>

namespace app
{
	const char* const SCOPE = "board:play puzzle:read puzzle:write";

	std::string scopeWords()
	{
		std::string s;
		for (const char* p = SCOPE; *p; p++) s += *p == ' ' ? std::string(", ") : std::string(1, *p);
		return s;
	}

	Allows allows(const std::string& scopes)
	{
		bool play = false, read = false, write = false;
		for (size_t i = 0; i < scopes.size();)
		{
			const size_t end = std::min(scopes.find_first_of(", ", i), scopes.size());
			const std::string one = scopes.substr(i, end - i);
			i = end + 1;
			if (one == "board:play") play = true;
			else if (one == "puzzle:read") read = true;
			else if (one == "puzzle:write") write = true;
			else if (!one.empty()) return Allows::Wrong;
		}
		return !play ? Allows::Wrong : read && write ? Allows::All : Allows::Play;
	}

	std::string base64url(std::string_view b)
	{
		static const char set[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
		std::string s;
		uint32_t have = 0;
		int bits = 0;
		for (unsigned char c : b)
		{
			have = have << 8 | c;
			for (bits += 8; bits >= 6; bits -= 6) s += set[have >> (bits - 6) & 63];
		}
		if (bits) s += set[have << (6 - bits) & 63];
		return s;
	}

	std::string randomText(size_t bytes)
	{
		std::string b(bytes, 0);
		return getrandom(&b[0], bytes, 0) == (ssize_t)bytes ? base64url(b) : "";
	}

	std::string challenge(const std::string& verifier)
	{
		Sha256 s;
		s.add(verifier.data(), verifier.size());
		return base64url(s.raw());
	}

	bool sameSecret(const std::string& a, const std::string& b)
	{
		if (a.size() != b.size()) return false;
		volatile unsigned char d = 0;
		for (size_t i = 0; i < a.size(); i++) d = d | (unsigned char)(a[i] ^ b[i]);
		return d == 0;
	}

	bool goodToken(const std::string& s)
	{
		return s.size() >= 8 && s.size() <= 512 && s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_") == s.npos;
	}

	std::string writeAccount(const Account& a)
	{
		return "token=" + a.token + "\nid=" + a.id + "\nname=" + a.name + "\nexpires=" + (a.expires ? std::to_string(a.expires) : "") + "\npuzzles=" + (a.puzzles ? "yes" : "no") + "\n";
	}
	Account readAccount(const std::string& text)
	{
		Account a;
		std::istringstream in(text);
		for (std::string l; std::getline(in, l);)
		{
			if (!l.empty() && l.back() == '\r') l.pop_back();
			const size_t eq = l.find('=');
			if (eq == l.npos) continue;
			const std::string k = l.substr(0, eq), v = l.substr(eq + 1);
			if (k == "token") a.token = v;
			else if (k == "id") a.id = v;
			else if (k == "name") a.name = v;
			else if (k == "expires") a.expires = atoll(v.c_str());
			else if (k == "puzzles") a.puzzles = v == "yes";
		}
		if (!goodToken(a.token) || a.id.empty()) return {};
		if (a.name.empty()) a.name = a.id;
		return a;
	}

	int daysLeft(const Account& a, int64_t now) { return !a.expires ? -1 : (int)std::max<int64_t>(0, (a.expires - now) / 86400); }

	namespace
	{
		AuthResult failed(const HttpResult& r)
		{
			AuthResult a;
			a.what = !r.status ? r.certificate && clockWaiting() ? AuthResult::Clock : AuthResult::Offline
				: r.status == 429 || r.status >= 500 ? AuthResult::Busy : AuthResult::Refused;
			a.detail = r.status ? std::to_string(r.status) + " " + apiError(r.body).substr(0, 200) : r.error;
			return a;
		}
		AuthResult whose(Http& h, const std::string& token, int line = 0)
		{
			Request q;
			q.line = line;
			q.url = server("https://lichess.org") + "/api/account";
			q.headers = {bearer(token)};
			const HttpResult r = ask(h, q);
			if (!r.ok()) return failed(r);
			const Json j = Json::parse(r.body);
			AuthResult a;
			a.account.token = token;
			a.account.id = j["id"].str();
			a.account.name = j["username"].str();
			if (a.account.id.empty() || a.account.name.empty()) { a.what = AuthResult::Busy; a.detail = "no name in the answer"; return a; }
			const Json &rapid = j["perfs"]["rapid"], &classical = j["perfs"]["classical"], &puzzle = j["perfs"]["puzzle"];
			if (rapid["games"].integer() > 0) { a.ratings.rapid = (int)rapid["rating"].integer(); a.ratings.rapidGuess = rapid["prov"].boolean; }
			if (classical["games"].integer() > 0) { a.ratings.classical = (int)classical["rating"].integer(); a.ratings.classicalGuess = classical["prov"].boolean; }
			if (puzzle["games"].integer() > 0) { a.ratings.puzzle = (int)puzzle["rating"].integer(); a.ratings.puzzleGuess = puzzle["prov"].boolean; }
			a.what = AuthResult::Ok;
			return a;
		}
		AuthResult whoseSurely(Http& h, const std::string& token)
		{
			AuthResult a;
			for (int i = 0; i < 3; i++)
			{
				if (i && !nap(h, bootMs() + 1000 * i)) break;
				a = whose(h, token);
				if (a.what == AuthResult::Ok || a.what == AuthResult::Refused) break;
			}
			return a;
		}
	}

	bool revoke(Http& h, const std::string& token)
	{
		Request q;
		q.method = "DELETE";
		q.url = server("https://lichess.org") + "/api/token";
		q.headers = {bearer(token)};
		const HttpResult r = ask(h, q);
		logf("account: a token taken back: %ld %s", r.status, r.error.c_str());
		return r.ok() || r.status == 401;
	}

	AuthResult signIn(Http& h, const Permit& p)
	{
		Request q;
		q.method = "POST";
		q.url = server("https://lichess.org") + "/api/token";
		q.headers = {"Content-Type: application/x-www-form-urlencoded"};
		q.body = "grant_type=authorization_code&code=" + urlEncode(p.code) + "&code_verifier=" + urlEncode(p.verifier)
			+ "&redirect_uri=" + urlEncode(p.redirect) + "&client_id=" + urlEncode(APP_ID);
		const HttpResult r = ask(h, q);
		if (!r.ok()) return failed(r);
		const Json j = Json::parse(r.body);
		const std::string token = j["access_token"].str();
		AuthResult a;
		if (!goodToken(token)) { a.what = AuthResult::Busy; a.detail = "no token in the answer"; return a; }
		a = whoseSurely(h, token);
		if (a.what != AuthResult::Ok) { revoke(h, token); return a; }
		// (its refresh_token is a dummy: a token can't be made longer)
		if (const long long s = j["expires_in"].integer(); s > 0) a.account.expires = time(nullptr) + s;
		a.account.puzzles = true;	// (as it was asked for: Lichess's page allows all of it or nothing)
		return a;
	}

	AuthResult signInWith(Http& h, const std::string& token)
	{
		AuthResult a;
		if (!goodToken(token)) { a.what = AuthResult::NoToken; return a; }
		Request q;
		q.method = "POST";
		q.url = server("https://lichess.org") + "/api/token/test";
		q.headers = {"Content-Type: text/plain"};
		q.body = token;
		const HttpResult r = ask(h, q);
		if (!r.ok()) return failed(r);
		const Json j = Json::parse(r.body);
		const Json& t = j[token.c_str()];
		if (t.type != Json::Object) { a.what = AuthResult::Refused; a.detail = "not a token Lichess knows"; return a; }
		const Allows may = allows(t["scopes"].str());
		if (may == Allows::Wrong) { a.what = AuthResult::Scope; return a; }
		a = whoseSurely(h, token);
		if (a.what == AuthResult::Ok) a.account.expires = t["expires"].integer() / 1000;	// (null: it never ends)
		a.account.puzzles = may == Allows::All;
		return a;
	}

	AuthResult lookUp(Http& h, const Account& a)
	{
		AuthResult r = whose(h, a.token, lineNow());
		// (a 401 for another reason, such as an e-mail address to be confirmed, says nothing against the token)
		if (r.what == AuthResult::Refused && r.detail != "401 No such token") r.what = AuthResult::Busy;
		r.account.expires = a.expires;
		r.account.puzzles = a.puzzles;
		return r;
	}
}
