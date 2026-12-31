#pragma once
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace app
{
	// Where the pieces stand, to be drawn: no rules. A square is 0 for a1, 7 for h1, 63 for h8; -1: none.
	struct Placement
	{
		std::array<char, 64> at{};	// 'P'...'k', 0: empty
		bool whiteToMove = true;
		int plies = 0;	// moves by either side before this position, by the FEN's own count
	};
	std::optional<Placement> readFen(std::string_view fen);

	struct LastMove { int from = -1, to = -1; };
	// The last move's two squares, for a position it has led to. Lichess TV writes castling as the king taking its rook (e1h1):
	// the king's own square after it is given. Neither of them where it isn't a move (a drop, "").
	LastMove readLastMove(const Placement& after, std::string_view uci);
	int squareAt(std::string_view name);	// "e4"; -1: not one
	extern const char* const START_FEN;
}
