#pragma once
#include "gfx.h"
#include "ui/atlas.h"
#include <string>

namespace app
{
	// The twelve pieces on one panel, at the sizes they're used in: a square of the big board, small ones for what's been
	// taken, large ones to decorate. Made from the drawings in assets/pieces/cburnett by tools/make-pieces.py.
	class Pieces
	{
	public:
		bool load(Panel& p, const std::string& dir);
		void close() { all.close(); }	// before its panel
		void draw(Panel& p, char piece, int x, int y, int size, int alpha = 255) const;	// 'P'...'k', in a box of that many units

	private:
		Atlas all;	// PNBRQKpnbrqk
	};
}
