#include "ui/qr.h"
#include "theme.h"
#include "qrcodegen/qrcodegen.hpp"
#include <algorithm>

namespace app
{
	void Qr::set(const std::string& text)
	{
		const auto q = qrcodegen::QrCode::encodeText(text.c_str(), qrcodegen::QrCode::Ecc::MEDIUM);
		size = q.getSize();
		on.clear();
		for (int y = 0; y < size; y++)
			for (int x = 0; x < size; x++) on.push_back(q.getModule(x, y));
	}

	int Qr::draw(Panel& p, int y0, int most) const
	{
		// the quiet edge a camera needs is four cells
		const int cells = size + 8, cell = std::max(1, most / cells), wide = cells * cell, x0 = (W - wide) / 2;
		p.shadow(x0, y0 + 3, wide, wide, 14, 14, theme.shade);
		p.round(x0, y0, wide, wide, 14, {255, 255, 255, 255});
		for (int y = 0; y < size; y++)
			for (int x = 0; x < size; x++)
				if (on[y * size + x]) p.fill(x0 + (x + 4) * cell, y0 + (y + 4) * cell, cell, cell, {0, 0, 0, 255});
		return y0 + wide;
	}
}
