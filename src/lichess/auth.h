#pragma once
#include "net/http.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace app
{
	// Signing in to Lichess (OAuth with PKCE, RFC 7636) and what's kept of it.
	std::string base64url(std::string_view bytes);
	std::string randomText(size_t bytes);	// base64url of that many random bytes; "": the system has none
	std::string challenge(const std::string& verifier);	// base64url of its SHA-256
	bool sameSecret(const std::string& a, const std::string& b);	// takes as long wherever they differ

	struct Account
	{
		std::string token, id, name;	// id: the name in small letters
		int64_t expires = 0;	// unix seconds; 0: never, or not told
		bool puzzles = false;	// its puzzle rating may be read and changed: not with a sign-in from before 0.7.0
		explicit operator bool() const { return !token.empty(); }
	};
	std::string writeAccount(const Account& a);	// account.conf
	Account readAccount(const std::string& text);	// an empty one where it isn't whole
	bool goodToken(const std::string& s);	// can be one: it goes into a header as it is
	int daysLeft(const Account& a, int64_t unixNow);	// -1: no end known

	struct Ratings { int rapid = 0, classical = 0, puzzle = 0; bool rapidGuess = false, classicalGuess = false, puzzleGuess = false; };	// 0: no games yet; Guess: few games, "1500?"

	// What the phone brings back, and what's needed to make a token of it
	struct Permit { std::string code, verifier, redirect; };
	extern const char* const SCOPE;	// to play, and to solve puzzles for the rating; nothing else
	std::string scopeWords();	// the same with commas
	enum class Allows { Wrong, Play, All };	// Play: no puzzles, and nothing that isn't needed
	Allows allows(const std::string& scopes);	// as Lichess lists them, in any order

	struct AuthResult
	{
		enum What { Ok, Offline, Clock, Busy, Refused, Scope, NoToken } what = Offline;
		// Offline: no answer. Clock: the handheld's isn't set yet. Busy: Lichess asks for a pause, or has trouble itself.
		// Refused: not that code or token. Scope: the token may do more than is needed, or less. NoToken: there's none in the file
		Account account;
		Ratings ratings;
		std::string detail;	// Lichess's own words, for the log and the screen; never a secret
	};
	// For a worker thread. None keeps a token that didn't get as far as a name: it's taken back.
	AuthResult signIn(Http& h, const Permit& p);
	AuthResult signInWith(Http& h, const std::string& token);	// one made by hand on Lichess's page
	AuthResult lookUp(Http& h, const Account& a);	// Refused: the token is no more
	bool revoke(Http& h, const std::string& token);	// true: Lichess doesn't know it (any more)
}
