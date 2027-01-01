#include "account.h"
#include "applog.h"
#include "clock.h"
#include "lang.h"
#include "store.h"
#include "version.h"
#include <fstream>
#include <sstream>
#include <unistd.h>

namespace app
{
	void Accounts::start(const std::string& d, Jobs* j, std::function<void(const std::string&)> s, std::function<void()> c)
	{
		dir = d;
		jobs = j;
		say = std::move(s);
		changed = std::move(c);
		std::ifstream in(dir + "/account.conf");
		std::stringstream all;
		all << in.rdbuf();
		account = readAccount(all.str());
		logf("account: %s", account ? "signed in" : "none");
	}

	std::string Accounts::filePlace() const { return std::string("home/.config/") + APP_ID + "/token.txt"; }

	bool Accounts::save(const Account& a) { return writeWhole(dir + "/account.conf", writeAccount(a), 0600); }

	void Accounts::drop()
	{
		removeWhole(dir + "/account.conf");
		account = {};
		rates = {};
	}

	void Accounts::takeBack(const std::string& token)
	{
		jobs->run([token](Http& h) { revoke(h, token); return Jobs::Done(); });
	}

	std::string Accounts::why(const AuthResult& r, Doing how) const
	{
		switch (r.what)
		{
		case AuthResult::Offline: return tr("Lichess can't be reached. Check the Wi-Fi.");
		case AuthResult::Clock: return tr("The handheld's clock isn't set yet. Try again in a moment.");
		case AuthResult::Busy: return tr("Lichess can't do this right now ({1}). Try again in a while.", r.detail);
		case AuthResult::Refused: return how == WithFile ? tr("Lichess doesn't accept the token in token.txt.") : tr("Lichess didn't accept the sign-in. Scan the new code.");
		case AuthResult::Scope: return tr("The token in token.txt must allow {1} and nothing else.", scopeWords());
		case AuthResult::NoToken: return tr("There is no token in token.txt.");
		case AuthResult::Ok: break;
		}
		return "";
	}

	void Accounts::signIn(const Permit& p)
	{
		doing = WithCode;
		jobs->run([this, p, of = ++turn](Http& h) {
			const AuthResult r = app::signIn(h, p);
			return [this, r, of] { finish(r, WithCode, of, true); };
		});
		changed();
	}

	void Accounts::cancel()
	{
		if (doing != WithCode && doing != WithFile) return;
		if (doing == WithFile) fileDone = true;	// (not read again by itself)
		turn++;
		doing = Nothing;
		changed();
	}

	void Accounts::fromFile() { if (!busy()) readFile(true); }

	void Accounts::readFile(bool asked)
	{
		std::ifstream in(dir + "/token.txt");
		if (!in) { if (asked) say(tr("Make a token at {1} that allows only {2}, and save it on the card:", "lichess.org/account/oauth/token/create", scopeWords()) + " " + filePlace()); return; }
		std::string token;
		in >> token;
		if (token.compare(0, 3, "\xEF\xBB\xBF") == 0) token.erase(0, 3);	// (what some editors begin a file with)
		doing = WithFile;
		jobs->run([this, token, of = ++turn, asked](Http& h) {
			const AuthResult r = signInWith(h, token);
			return [this, r, of, asked] { finish(r, WithFile, of, asked); };
		});
		changed();
	}

	void Accounts::finish(const AuthResult& r, Doing how, int of, bool asked)
	{
		if (of != turn)
		{
			// called off meanwhile. (A token made by hand is the user's own to keep)
			if (r.what == AuthResult::Ok && how == WithCode) takeBack(r.account.token);
			return;
		}
		doing = Nothing;
		if (r.what != AuthResult::Ok)
		{
			logf("account: not signed in: %s", r.detail.c_str());
			// (a file read by itself is tried again later, when it may only have been the connection)
			const bool later = !asked && (r.what == AuthResult::Offline || r.what == AuthResult::Clock || r.what == AuthResult::Busy);
			if (!later) { fileDone = fileDone || how == WithFile; say(why(r, how)); }
			changed();
			return;
		}
		const std::string old = account.token;
		account = r.account;
		rates = r.ratings;
		looked = true;
		if (how == WithFile) fileDone = true;	// (it stays there when the card can't be written to)
		const bool kept = save(account);
		logf("account: signed in%s", kept ? "" : ", but it can't be saved");
		if (how == WithFile && kept) removeWhole(dir + "/token.txt");
		if (!old.empty() && old != account.token) takeBack(old);
		say(kept ? tr("Signed in as {1}", account.name) : tr("Signed in, but the card can't be written to: only until the app is closed."));
		changed();
	}

	void Accounts::puzzleRating(const std::string& token, int rating, bool guess)
	{
		if (!account || account.token != token || (rates.puzzle == rating && rates.puzzleGuess == guess)) return;
		rates.puzzle = rating;
		rates.puzzleGuess = guess;
		changed();
	}

	void Accounts::noPuzzles(const std::string& token)
	{
		if (!account || account.token != token || !account.puzzles) return;
		logf("account: puzzles aren't allowed");
		account.puzzles = false;
		save(account);
		changed();
	}

	void Accounts::refused(const std::string& token, const std::string& why)
	{
		// (a 401 for another reason, such as an e-mail address to be confirmed, says nothing against the token)
		if (!account || account.token != token || leaving() || why != "No such token") return;
		logf("account: its token is no more");
		drop();
		say(tr("The sign-in has ended. Sign in again in the settings."));
		changed();
	}

	void Accounts::signOut()
	{
		if (busy() || !account) return;
		doing = Leaving;
		jobs->run([this, token = account.token](Http& h) {
			const bool gone = revoke(h, token);
			return [this, gone, token] {
				doing = Nothing;
				const bool byHand = token.compare(0, 4, "lip_") == 0;
				drop();
				say(gone ? tr("Signed out") : tr("Signed out here, but Lichess couldn't be told. Take the access back at {1}", byHand ? "lichess.org/account/oauth/token" : "lichess.org/account/security"));
				changed();
			};
		});
		changed();
	}

	void Accounts::look(int64_t now)
	{
		if (busy() || looking || now < lookAt || looks >= 20) return;
		lookAt = now + 30000;
		if (!fileDone && access((dir + "/token.txt").c_str(), F_OK) == 0) { looks++; readFile(false); return; }
		if (!account || looked) return;
		looks++;
		looking = true;
		jobs->run([this, a = account](Http& h) {
			const AuthResult r = lookUp(h, a);
			return [this, r, token = a.token] {
				looking = false;
				if (account.token != token || leaving()) return;
				if (r.what == AuthResult::Ok)
				{
					looked = true;
					rates = r.ratings;
					if (account.name != r.account.name) { account.name = r.account.name; save(account); }
				}
				else if (r.what == AuthResult::Refused)
				{
					refused(token, "No such token");
					return;
				}
				changed();
			};
		});
	}
}
