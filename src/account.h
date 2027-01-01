#pragma once
#include "jobs.h"
#include "lichess/auth.h"
#include <cstdint>
#include <functional>
#include <string>

namespace app
{
	// The Lichess account the handheld is signed in to: account.conf in the state folder, and what's asked about it. Goes on
	// by itself whatever is on screen: a code that came back from the phone is good once, and for two minutes. Main thread only.
	class Accounts
	{
	public:
		// say: something the user should know; changed: something of it looks different
		void start(const std::string& dir, Jobs* jobs, std::function<void(const std::string&)> say, std::function<void()> changed);
		const Account& now() const { return account; }
		const Ratings& ratings() const { return rates; }
		bool busy() const { return doing != Nothing; }
		bool leaving() const { return doing == Leaving; }

		void signIn(const Permit& p);
		void cancel();	// the sign-in under way: a token that still comes is taken back
		void fromFile();	// token.txt, made by hand on Lichess's page
		void signOut();
		void look(int64_t now);	// now and then, while there's Wi-Fi: a token file put there, and whether the account still is one
		// (token: what Lichess was asked with. Another account may have been signed in meanwhile, and it isn't meant)
		void puzzleRating(const std::string& token, int rating, bool guess);	// what it is now
		void noPuzzles(const std::string& token);	// Lichess says the sign-in doesn't allow them after all
		void refused(const std::string& token, const std::string& why);	// a 401 to a request made with it: signed out, if Lichess doesn't know it any more
		std::string filePlace() const;	// where the file goes, as seen on the card

	private:
		enum Doing { Nothing, WithCode, WithFile, Leaving };
		void readFile(bool asked);
		void finish(const AuthResult& r, Doing how, int of, bool asked);
		bool save(const Account& a);
		void drop();
		void takeBack(const std::string& token);
		std::string why(const AuthResult& r, Doing how) const;
		std::string dir;
		Jobs* jobs = nullptr;
		std::function<void(const std::string&)> say;
		std::function<void()> changed;
		Account account;
		Ratings rates;
		Doing doing = Nothing;
		int turn = 0;	// which sign-in is meant: an older one's answer isn't
		int64_t lookAt = 0;
		int looks = 0;
		bool fileDone = false, looking = false, looked = false;
	};
}
