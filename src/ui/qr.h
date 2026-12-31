#pragma once
#include "gfx.h"
#include <string>
#include <vector>

namespace app
{
	class Qr
	{
	public:
		void set(const std::string& text);
		int draw(Panel& p, int y, int most) const;	// in the middle, at most that wide; where it ends below

	private:
		std::vector<bool> on;
		int size = 0;
	};
}
