#include "ui/pieces.h"
#include <cstring>

namespace app
{
	bool Pieces::load(Panel& p, const std::string& dir)
	{
		return all.load(p.ren, dir, p.scale > 1 ? std::vector<int>{32, 96, 240} : std::vector<int>{20, 60, 150}, 12);
	}

	void Pieces::draw(Panel& p, char piece, int x, int y, int size, int alpha) const
	{
		static const char ORDER[] = "PNBRQKpnbrqk";
		if (const char* at = piece ? strchr(ORDER, piece) : nullptr) all.draw(p.ren, (int)(at - ORDER), p.px(x, y, size, size), {255, 255, 255, (Uint8)alpha});
	}
}
