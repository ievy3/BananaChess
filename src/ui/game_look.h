#pragma once
#include "chess/fen.h"
#include "gfx.h"
#include "ui/pieces.h"
#include <string>
#include <vector>

namespace app
{
	// What a game's panels have, whoever plays it.
	void drawSide(Panel& p, const Pieces& pieces, int x, int y, int r, bool white);	// a side's sign: its king on a disc, (x, y) its middle

	// A player, on the top panel's edge (y 0 or 404, 76 high) or beside the board on the bottom one (y 4 or 404, 148x72)
	struct Side
	{
		bool white = true, turn = false, won = false, low = false;	// low: the clock is running out
		std::string name, say;	// say: what's at its other end, a clock or a word
		bool clock = false;	// say is one
		std::string taken;	// the other side's pieces it has taken
		int ahead = 0;	// by so much
	};
	void drawBand(Panel& p, const Pieces& pieces, int y, const Side& s);
	void drawSeat(Panel& p, const Pieces& pieces, int y, const Side& s);
	std::string takenBy(bool white, const Placement& b);	// by what's missing on the board: "ppn"
	void drawMoves(Panel& p, const std::vector<std::string>& san, size_t ply);	// from y 82 to 398, x 8 to 396; ply: what's on the board
	void drawKeys(Panel& p);	// what the buttons do, at the bottom of the column beside the moves
	void say(Panel& p, int& y, const std::string& s, int size, SDL_Color c, bool bold);	// a line or several in that column (x 418 to 620)
}
