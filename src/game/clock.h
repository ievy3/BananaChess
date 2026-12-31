#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

namespace app
{
	// Both players' clocks as the server last told them, running on from the moment that came in. All in ms.
	struct ChessClock
	{
		static constexpr int64_t LOW = 20000, TENTHS = 10000;
		bool timed = false;	// a game with clocks
		bool runs = false;	// both have moved, and it isn't over
		bool whiteMoves = true;
		int64_t white = 0, black = 0, at = 0;	// at: when they were told (bootMs)

		int64_t left(bool isWhite, int64_t now) const
		{
			const int64_t v = isWhite ? white : black;
			return std::max<int64_t>(0, runs && whiteMoves == isWhite ? v - std::max<int64_t>(0, now - at) : v);
		}
		int msToNext(int64_t now) const	// till one of them looks different; -1: neither does by itself
		{
			const int64_t l = left(whiteMoves, now);
			if (!timed || !runs || !l) return -1;
			return (int)(l % (l < TENTHS ? 100 : 1000)) + 1;
		}
		static std::string text(int64_t ms)
		{
			char b[32];
			const long long s = ms / 1000;
			if (ms < TENTHS) snprintf(b, sizeof b, "%lld.%lld", s, (long long)(ms / 100 % 10));
			else if (s >= 3600) snprintf(b, sizeof b, "%lld:%02lld:%02lld", s / 3600, s / 60 % 60, s % 60);
			else snprintf(b, sizeof b, "%lld:%02lld", s / 60, s % 60);
			return b;
		}
	};
}
