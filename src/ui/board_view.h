#pragma once
#include "chess/fen.h"
#include "ui/board_input.h"
#include "ui/pieces.h"

namespace app
{
	struct BoardLook
	{
		int x = 0, y = 0, cell = 60;
		bool blackBelow = false;
		bool names = true;	// a to h and 1 to 8 along its edges
		LastMove last;
		int check = -1;	// a king
	};
	// The last move seen being made: its piece slides from the one square to the other. One for each board that's shown.
	class Slide
	{
	public:
		enum Seen { Nothing, Moved, Taken };
		// what's about to be drawn; still: it's put there at once (a finger has brought it). Gives what has happened on the board
		Seen see(const Placement& b, const LastMove& last, bool still = false);
		float at() const;	// 0: just begun, 1: there
		int to() const { return move.to; }
		int from() const { return move.from; }

	private:
		Placement was;
		LastMove move;
		bool any = false;
		int64_t begun = -1000;
	};
	void drawBoard(Panel& p, const Pieces& pieces, const Placement& board, const BoardLook& look, const Slide* slide = nullptr);
	void drawBadge(Panel& p, int x, int y, bool right);	// what a puzzle says to the move made to this square, in its corner: a tick or a cross
	void drawFrame(Panel& p, int x, int y, int size);	// the wood around a board that doesn't fill its panel
	// the bottom panel's board, with what a finger or the d-pad is doing on it
	void drawPlay(Panel& p, const Pieces& pieces, const Moment& m, const BoardInput& in, const Slide* slide = nullptr);
}
