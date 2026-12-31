#pragma once
#include "chess/fen.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace app
{
	struct TvPlayer
	{
		std::string name, title;	// title: "GM", "BOT", or ""
		int rating = 0;	// 0: none
		int computer = 0;	// Lichess's own, its level
	};
	// One line of a TV feed. The game is told once, as it begins to be shown; then each move.
	struct TvEvent
	{
		enum Kind { Game, Move } kind = Move;
		std::string id;	// Game
		bool blackBelow = false;	// Game: which side it's shown from
		TvPlayer white, black;	// Game
		Placement board;
		LastMove last;	// Move
		int whiteClock = -1, blackClock = -1;	// Move: seconds; -1: none. (The ones that come with a Game are wrong, and left out)
	};
	std::optional<TvEvent> readTv(std::string_view line);	// none: not one of these, or broken

	// A game's own stream: all of it first, then its state after every change.
	struct GameSide
	{
		std::string id, name, title;	// (Lichess's computer has none of them)
		int rating = 0;	// 0: none
		bool guess = false;	// few games: "1500?"
		int computer = 0;	// its level
		std::optional<int> change;	// of the rating, once the game is over
	};
	struct GameState
	{
		std::string moves;	// every move there is, with spaces between them: fewer after one was taken back
		std::string status, winner;	// winner: "white", "black", ""
		int64_t white = 0, black = 0;	// the clocks, ms
		bool whiteDraw = false, blackDraw = false, whiteBack = false, blackBack = false;	// this side offers a draw, wants a move back
		int64_t firstMs = -1;	// till the first move has to be made; -1: that's over
		bool going() const { return status == "started" || status == "created"; }
	};
	struct GameEvent
	{
		enum Kind { Full, State, Gone, Other } kind = Other;	// Gone: whether the opponent is there; Other: chat and the like
		// Full
		std::string id, variant, fen;	// fen: where it began, or "startpos"
		GameSide white, black;
		bool rated = false, timed = false;
		int64_t initial = 0, increment = 0;	// timed: ms
		GameState state;	// Full, State
		bool gone = false;	// Gone
		int64_t claimMs = 0;	// gone: till the win may be claimed
	};
	std::optional<GameEvent> readGame(std::string_view line);	// none: broken

	// A game of this account's that isn't over
	struct Playing
	{
		std::string id;
		bool white = true;	// this side is ours
		bool mine = false;	// and it's our move
		bool computer = false;	// against Lichess's own
		int level = 0;
		std::string rival;	// a person's name
		int rating = 0;	// theirs
		bool lobby = false;	// it came of looking for an opponent
		std::string speed;	// "rapid"...
		bool rated = false;
		bool timed = false;
		bool playable = false;	// ordinary chess, at a speed other apps may play
		Placement board;
		LastMove last;
	};
	struct AccountEvent
	{
		enum Kind { Start, Finish, Other } kind = Other;	// Other: a challenge and the like
		Playing game;
		std::optional<int> change;	// Finish: of our rating
	};
	std::optional<AccountEvent> readAccountEvent(std::string_view line);	// none: broken
	std::optional<std::vector<Playing>> readPlayingList(const std::string& body);	// /api/account/playing; none: broken
	bool goodGameId(const std::string& s);	// it goes into addresses as it is
}
