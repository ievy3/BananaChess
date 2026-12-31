#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

namespace app
{
	// A clock as Lichess TV tells it: whole seconds with each move, and the side to move's runs on from there.
	struct TvClock
	{
		int seconds = -1;	// -1: not known, or a game without one
		bool runs = false;
		int64_t at = 0;	// when they were told (bootMs)

		int left(int64_t now) const { return seconds < 0 ? -1 : runs ? std::max<int64_t>(0, seconds - (now - at) / 1000) : seconds; }
		int msToNext(int64_t now) const	// till it looks different; -1: it doesn't by itself
		{
			return seconds < 0 || !runs || left(now) == 0 ? -1 : (int)(1000 - std::max<int64_t>(0, now - at) % 1000);
		}
		static std::string text(int s)
		{
			if (s < 0) return "";
			char b[32];
			if (s >= 3600) snprintf(b, sizeof b, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
			else snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60);
			return b;
		}
	};
}
