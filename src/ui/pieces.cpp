#include "ui/pieces.h"
#include "lang.h"
#include <cstring>

namespace app
{
	static const char* const FOLDERS[PIECES_COUNT] = {"", "/club", "/simple", "/banana"};
	const char* const PIECES_NAMES[PIECES_COUNT] = {N_("Classic"), N_("Club"), N_("Simple"), N_("Banana")};
	int piecesNow = 0;

	bool Pieces::load(Panel& p, const std::string& d)
	{
		dir = d;
		get(p, 0);
		return state[0] == 1;
	}

	const Atlas& Pieces::get(Panel& p, int i) const
	{
		if (i < 0 || i >= PIECES_COUNT) i = 0;
		if (!state[i])
		{
			state[i] = sets[i].load(p.ren, dir + FOLDERS[i], p.scale > 1 ? std::vector<int>{32, 96, 240} : std::vector<int>{20, 60, 150}, 12) ? 1 : 2;
			if (state[i] == 2) sets[i].close();
		}
		return sets[state[i] == 1 ? i : 0];
	}

	void Pieces::draw(Panel& p, char piece, int x, int y, int size, int alpha, int set) const
	{
		static const char ORDER[] = "PNBRQKpnbrqk";
		if (const char* at = piece ? strchr(ORDER, piece) : nullptr) get(p, set < 0 ? piecesNow : set).draw(p.ren, (int)(at - ORDER), p.px(x, y, size, size), {255, 255, 255, (Uint8)alpha});
	}
}
