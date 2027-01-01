#pragma once
#include "chess/fen.h"
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace app
{
	// What there is to see after some number of moves.
	struct Moment
	{
		Placement board;
		LastMove last;	// castling: where the king itself stands now
		int check = -1;	// the king in check
		int material = 0;	// in pawns; above 0: White is ahead
	};
	struct Target
	{
		int square;
		bool capture, promotion;
	};
	enum class Ending { None, Checkmate, Stalemate, Material, Moves75 };	// (Material: neither side can win any more)

	// A game of ordinary chess: a position and the moves that led to it. Moves are written as Lichess does (UCI: e2e4, e7e8q,
	// castling e1g1); only legal ones are ever taken. Cheap to copy. rules.cpp alone knows the library behind it.
	class Position
	{
	public:
		Position();	// a game's start
		// "startpos" or a FEN, and moves with spaces between them; none if any of it is wrong
		static std::optional<Position> from(std::string_view fen, std::string_view moves);
		static std::optional<Position> fromSan(std::string_view moves);	// a game from its start, written as people do: "e4 e5 Nf3"; none if a move isn't clear
		bool play(std::string_view uci);	// castling as the king onto its rook (e1h1) is understood too
		std::vector<Target> targets(int from) const;	// castling: both the king's square and the rook's
		std::string uci(int from, int to, char promotion = 0) const;	// promotion: q r b n. "": not legal
		size_t plies() const { return ucis.size(); }
		const Moment& at(size_t ply) const { return seen[ply < seen.size() ? ply : seen.size() - 1]; }	// 0: before the first move
		const Moment& now() const { return seen.back(); }
		bool whiteToMove() const { return now().board.whiteToMove; }
		const std::vector<std::string>& san() const { return sans; }
		std::string moves() const;	// as from() takes them
		std::string fen() const { return start; }	// where it began
		Position before() const;	// without its last move
		// for a game no server watches over
		Ending ending() const;
		bool canClaimDraw() const;	// the position is there for the third time, or 50 moves each without a capture or a pawn's move

	private:
		struct Rules;
		Position(std::string fen, std::shared_ptr<const Rules> r);
		bool push(Rules& r, std::string_view uci);
		void look(const Rules& r, LastMove last);
		std::shared_ptr<const Rules> rules;
		std::string start;
		std::vector<std::string> ucis, sans;
		std::vector<Moment> seen;
	};
}
