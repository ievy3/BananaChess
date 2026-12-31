#pragma once
#include "chess/tv_clock.h"
#include "lichess/events.h"

namespace app
{
	// The game a TV channel shows, as its lines tell it.
	struct TvGame
	{
		bool known = false;	// there is one
		TvEvent about;	// its players and which side is below
		Placement board;
		LastMove last;
		TvClock white, black;
		int64_t lostAt = 0;	// since when nothing is heard; 0: the connection is there

		void take(const TvEvent& e, int64_t at)
		{
			lostAt = 0;
			if (e.kind == TvEvent::Game)
			{
				// After a lost connection the same game comes again, without its last move and with wrong clocks. If nobody has
				// moved since, what was known still holds: the clock that ran has run on.
				if (!known || e.id != about.id || e.board.at != board.at || e.board.whiteToMove != board.whiteToMove)
				{
					last = {};
					white = black = {};
				}
				about = e;
				known = true;
				board = e.board;
				return;
			}
			if (!known) return;
			board = e.board;
			last = e.last;
			// neither clock runs before both have moved
			const bool runs = board.plies >= 2;
			white = {e.whiteClock, runs && board.whiteToMove, at};
			black = {e.blackClock, runs && !board.whiteToMove, at};
		}
		// Lichess ends a feed after 60 s without a move, often on the slow channels: nothing is said of a short break, and
		// the clocks run on. In a longer one, and after a sleep, nobody knows them: they'd go down to a false 0:00.
		static constexpr int QUIET = 5000, CLOCKS = 10000;
		void lost(int64_t at) { if (!lostAt || at < lostAt) lostAt = std::max<int64_t>(1, at); }
		bool quiet(int64_t now) const { return known && lostAt && now - lostAt < QUIET; }
		bool clocks(int64_t now) const { return !lostAt || now - lostAt < CLOCKS; }
		int64_t nextChange(int64_t now) const	// 0: none by itself
		{
			for (int ms : {QUIET, CLOCKS})
				if (lostAt && now < lostAt + ms) return lostAt + ms;
			return 0;
		}
	};
}
