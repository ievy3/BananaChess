#pragma once
#include "net/http.h"
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>

namespace app
{
	// What became of the puzzles, on its way to Lichess, which reckons the puzzle rating from it. Kept till Lichess has it: without
	// Wi-Fi, and when the app is closed meanwhile (solves.conf in the state folder). The same one told twice changes nothing there.
	// Main thread only.
	class Solves
	{
	public:
		struct One { std::string id, angle; bool win = false, rated = false; };
		typedef std::function<void(const HttpResult&)> Then;
		typedef std::function<void(const std::string& path, const std::string& body, Then)> Send;
		// rating: the account's, as Lichess says it is now; barred: the sign-in doesn't allow it
		void start(const std::string& dir, Send send, std::function<void(int, bool)> rating, std::function<void()> barred);
		bool add(const std::string& who, const One& o);	// false: something has been told of this one before, and that is what counts
		void tick(int64_t now, const std::string& who);	// who: the account's id, "" while nothing can be sent for it
		void keep(int64_t now) { if (changed && now >= keepAt) save(); }	// (a moment after: mostly Lichess has it by then, and the card is left alone)
		void save();	// what's left, for the next time
		bool waiting(const std::string& id) const;
		std::optional<int> change(const std::string& id) const { const auto i = changes.find(id); return i == changes.end() ? std::nullopt : std::optional<int>(i->second); }	// of the rating
		static std::string body(const std::deque<One>& all, size_t n);

	private:
		void belongTo(const std::string& who);
		void answer(const HttpResult& r, size_t n);
		std::string dir, owner;
		Send send;
		std::function<void(int, bool)> rating;
		std::function<void()> barred;
		std::deque<One> left;
		std::set<std::string> known;
		std::map<std::string, int> changes;
		int64_t sendAt = 0, keepAt = 0;
		int fails = 0;	// one after another
		int turn = 0;	// another account's answer isn't meant
		bool sending = false, kept = false, changed = false;	// kept: there's a file; changed: it isn't what's left
	};
	// A rating as Lichess's puzzle answers have it: {"glicko":{"rating":1656.2,"deviation":57,"provisional":true}}
	struct Glicko { int rating = 0; bool guess = false; };
	std::optional<Glicko> readGlicko(const std::string& json);
}
