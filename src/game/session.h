#pragma once
#include "chess/rules.h"
#include "game/clock.h"
#include "lichess/events.h"
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace app
{
	// A game on Lichess, as its stream tells it and as it's played here. Knows neither the network nor the screen: what's to be
	// sent is asked for with commands(), and what became of it is told with answer(). The server alone decides what has been
	// played and how it ended; a move made here is only shown before that. Times are bootMs().
	class Session
	{
	public:
		struct Command
		{
			enum Kind { Move, TakeBack, Resign, Abort, Draw, NoDraw, NoBack, Claim } kind;	// TakeBack, Draw: and saying yes to one
			std::string uci;	// Move
			int number;	// for answer()
		};
		enum class Notice { None, Refused, Lost, Offered };	// Refused: the server said no, why() tells its words. Lost: it never got there. Offered: a draw, and it did

		Session(std::string id, std::string account) : id(std::move(id)), account(std::move(account)) {}
		// a line of the stream
		void take(const GameEvent& e, int64_t at);
		// The stream isn't there any more. severed: nothing that's under way will be answered (a sleep, another Wi-Fi)
		void lost(bool severed);
		void answer(int number, long status, const std::string& why, int64_t now);	// status 0: none came
		void tick(int64_t now);
		int64_t nextTick() const;	// 0: nothing to wait for
		std::vector<Command> commands();	// once each
		bool reopen() { return std::exchange(again, false); }	// once: the stream must be opened anew
		Notice notice() { return std::exchange(say, Notice::None); }	// once
		const std::string& why() const { return words; }

		bool play(const std::string& uci, int64_t now);
		bool takeBack(int64_t now);
		bool resign(int64_t now);	// or call it off, while that's still possible

		bool offerDraw(int64_t now);
		bool answerDraw(bool yes, int64_t now);	// the opponent's
		bool answerBack(bool yes, int64_t now);
		bool claim(int64_t now);	// the win: the opponent has left

		bool known() const { return !about.id.empty(); }	// what follows holds
		bool connected() const { return live; }
		bool playable() const { return !broken; }	// false: not ordinary chess, or moves nobody can read
		bool over() const { return known() && !state.going(); }
		bool computer() const { return them().computer > 0; }
		bool white() const { return meWhite; }	// our side
		const GameEvent& game() const { return about; }	// (its state is only the first one)
		const GameSide& us() const { return meWhite ? about.white : about.black; }
		const GameSide& them() const { return meWhite ? about.black : about.white; }
		const std::string& status() const { return state.status; }
		int result() const { return !over() || state.winner.empty() ? 0 : (state.winner == "white") == meWhite ? 1 : -1; }	// 1: we've won
		const Position& position() const { return pending.uci.empty() ? pos : ahead; }	// with the move that's on its way
		const ChessClock& clock() const { return time; }
		bool sending() const { return !pending.uci.empty(); }
		bool busy() const { return asked.number != 0; }	// something other than a move is on its way
		bool ourTurn() const { return known() && !over() && !broken && pos.whiteToMove() == meWhite; }
		bool canPlay() const { return live && ourTurn() && !sending() && !busy(); }
		bool canTakeBack() const { return live && known() && !over() && computer() && pos.plies() >= 2 && !sending() && !busy(); }
		bool canResign() const { return known() && !over() && !busy(); }
		// against a person
		bool canOffer() const { return live && known() && !over() && !broken && !computer() && pos.plies() >= 2 && !talk.number && !offering() && !drawOffered() && (offeredAt < 0 || (int)pos.plies() >= offeredAt + 21); }
		bool offering() const { return going() && (meWhite ? state.whiteDraw : state.blackDraw); }
		bool drawOffered() const { return going() && live && theirDraw() && !hushDraw; }	// and not answered yet
		bool backAsked() const { return going() && live && theirBack() && !hushBack; }
		bool canAnswerDraw() const { return drawOffered() && !sending() && !talk.number; }	// (a move on its way says no to it, and a yes after that would be an offer of ours)
		bool canAnswerBack() const { return backAsked() && !sending() && !busy() && !talk.number; }
		int64_t claimAt() const { return going() && live ? goneBy : 0; }	// the opponent has left, and then the win may be claimed; 0: they're there
		bool canClaim(int64_t now) const { return claimAt() && now >= goneBy && !ourTurn() && !talk.number; }
		int64_t firstBy() const { return going() ? first : 0; }	// till then whoever is to move has to make a first move; 0: that's over
		bool canAbort() const { return pos.plies() < 2; }	// and that's what resign() does then

	private:
		void apply(const GameState& s, int64_t at, bool full);
		bool going() const { return known() && !over() && !broken; }
		bool theirDraw() const { return !computer() && (meWhite ? state.blackDraw : state.whiteDraw); }
		bool ourBack() const { return !computer() && (meWhite ? state.whiteBack : state.blackBack); }
		bool theirBack() const { return !computer() && (meWhite ? state.blackBack : state.whiteBack); }
		bool tell(Command::Kind k);
		void unsaid(Notice n);	// what was told never got there, or was refused
		void open() { again = true; live = false; }
		static constexpr int LISTED = 5000;	// how long a move that was accepted may take to turn up in the list

		std::string id, account;
		GameEvent about;
		GameState state;
		Position pos, ahead;
		ChessClock time;
		bool meWhite = true, live = false, broken = false, again = false, begun = false;	// begun: the clocks have
		int bad = 0;	// states in a row that couldn't be read
		struct Pending
		{
			std::string uci;	// "": none
			size_t plies = 0;	// how many moves there were before it
			int number = 0;	// 0: nobody's answer is waited for
			int tries = 0;	// how often it has been sent without an answer
			bool unknown = false;	// no answer: only the whole game, told anew, says whether it was played
			bool accepted = false, refused = false;
			int64_t checkAt = 0, sendAt = 0;	// 0: not
		} pending;
		struct Asked { int number = 0; bool failed = false; int64_t checkAt = 0; bool yes = false; } asked;	// yes: to the opponent, who wants a move back
		struct Talk { int number = 0; Command::Kind kind = Command::Draw; bool reply = false; int before = -1; } talk;	// reply: to theirs; before: offeredAt was that. This is about draws and the like: no move waits for it
		bool hushDraw = false, hushBack = false;	// answered: what the server goes on saying is old
		int offeredAt = -1;	// after how many moves we offered a draw last. Lichess wants 20 between two, and says nothing of one that comes too early
		int64_t goneBy = 0, first = 0;
		std::vector<Command> out;
		int64_t syncAt = 0;	// the computer should have moved long before: the whole game is asked for again
		int syncs = 0;	// how often that has been done for this move
		int numbers = 0;
		Notice say = Notice::None;
		std::string words;
	};
}
