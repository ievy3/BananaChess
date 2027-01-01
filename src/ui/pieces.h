#pragma once
#include "gfx.h"
#include "ui/atlas.h"
#include <string>

namespace app
{
	// The twelve pieces on one panel, at the sizes they're used in: a square of the big board, small ones for what's been
	// taken, large ones to decorate. There are several sets
	// (the first from the drawings in assets/pieces/cburnett, the others the app's own, by tools/draw-pieces.py; the pictures
	// by tools/make-pieces.py): each is read when it's first drawn.
	constexpr int PIECES_COUNT = 4;
	extern const char* const PIECES_NAMES[PIECES_COUNT];
	extern int piecesNow;	// the set in use, on both panels
	class Pieces
	{
	public:
		bool load(Panel& p, const std::string& dir);	// the first, which stands in for one that can't be read
		void close() { for (auto& s : sets) s.close(); }	// before its panel
		void draw(Panel& p, char piece, int x, int y, int size, int alpha = 255, int set = -1) const;	// 'P'...'k', in a box of that many units

	private:
		const Atlas& get(Panel& p, int set) const;
		std::string dir;
		mutable Atlas sets[PIECES_COUNT];	// PNBRQKpnbrqk
		mutable int state[PIECES_COUNT] = {};	// 0: not read yet, 1: there, 2: can't be
	};
}
