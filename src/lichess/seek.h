#pragma once
#include "lichess/events.h"
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace app
{
	struct Wish
	{
		int minutes = 10, increment = 0;
		bool rated = false;
		std::string speed() const { return minutes * 60 + 40 * increment < 1500 ? "rapid" : "classical"; }
		std::string form() const { return "time=" + std::to_string(minutes) + "&increment=" + std::to_string(increment) + "&rated=" + (rated ? "true" : "false") + "&color=random"; }
	};
	// Looking for an opponent. Lichess holds a connection open for as long as it looks, and closes it without a word: whether
	// a game has begun is only told by the account's events, which tell of all older games too. So those are asked for first.
	// It knows no network: what's to be done comes out of acts(), what came of it goes back in.
	class Seeker
	{
	public:
		enum Phase { Off, Preparing, Looking, Checking, NotFound, Refused };	// Checking: the connection has ended, a game may still be told of
		struct Act { enum Kind { Ask, Open, Withdraw, Close } kind; int number; };	// Ask: which games go on. Withdraw: tell Lichess, then done(). Close: the connection
		// Until Lichess has heard of a Withdraw it may go on looking, and takes no other search meanwhile: it's said again till it has
		static constexpr int ARMED = 30000;	// how long a game may still turn up after it was called off
		static constexpr int RENEWED = 60000;	// Lichess ignores whoever joins right after a game, without a word: a rated search is begun once more

		void begin(const Wish& w, int64_t now);
		void cancel(int64_t now);
		void severed(int64_t now);	// a sleep, another Wi-Fi: every connection is dead
		void listening(bool yes) { heard = yes; }	// the account's events are open
		void games(int number, bool ok, const std::vector<Playing>& l, int64_t now);	// Ask's answer
		void ended(bool clean, int64_t now);	// the connection; clean: by Lichess
		void refused(long status, const std::string& why);
		void done(int number, bool heard, int64_t now);	// Withdraw's answer. heard: Lichess has it
		void start(const Playing& g, int64_t now);	// the account's events tell of a game
		void tick(int64_t now);
		int64_t nextTick() const;	// 0: nothing to wait for
		std::vector<Act> acts() { return std::exchange(out, {}); }	// once each
		std::string found() { return std::exchange(game, {}); }	// once: the game that has begun

		Phase phase() const { return at; }
		bool busy() const { return at == Preparing || at == Looking || at == Checking; }
		bool wants(int64_t now) const { return busy() || armed(now); }	// the account's events have to be open
		const Wish& wish() const { return now_.wish; }
		int64_t since() const { return from; }	// when it began to look
		long status() const { return number_; }	// Refused: 0: no answer
		const std::string& why() const { return words; }

	private:
		struct Hunt { Wish wish; std::set<std::string> known; int64_t until = 0; };	// a game that fits and isn't known is the one
		static bool fits(const Hunt& h, const Playing& g) { return g.lobby && g.playable && g.speed == h.wish.speed() && g.rated == h.wish.rated && !h.known.count(g.id); }
		// a game of the search called off last would still be taken: for a while, and for as long as Lichess may be looking
		bool armed(int64_t now) const { return old.until && (owed || (renewed && at == Preparing) || now < old.until); }
		int limit() const { return renewed ? 90000 : 20000; }	// how long Preparing may take
		void ask() { askAt = 0; asked = ++numbers; out.push_back({Act::Ask, asked}); }
		void withdraw() { withdrawing = ++numbers; owed = true; againAt = 0; out.push_back({Act::Withdraw, withdrawing}); }
		void retire(int64_t now);	// what is looked for may still turn up, but is being called off
		void close(int64_t now);
		void take(const std::string& id);
		Phase at = Off;
		Hunt now_, old;	// old: the one called off last
		std::vector<Act> out;
		std::string game, words;
		int numbers = 0, asked = 0, withdrawing = 0, tries = 0, repeats = 0, looks = 0;	// 0: no answer is waited for
		bool heard = false, listed = false, closing = false, owed = false, renewed = false;	// listed: the known games are; closing: the old connection is still to go; owed: Lichess hasn't heard of a Withdraw yet
		int64_t from = 0, checkAt = 0, closeAt = 0, againAt = 0, askAt = 0;	// askAt: Ask once more. closeAt: then the connection goes, answer or not; againAt: another Withdraw
		long number_ = 0;
	};
}
