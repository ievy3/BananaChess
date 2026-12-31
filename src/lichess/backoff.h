#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace app
{
	// How long to wait before a stream is opened again.
	struct Backoff
	{
		std::vector<int> steps;	// ms, the last one from there on
		int64_t eagerUntil = 0;	// till then every second: after a sleep the Wi-Fi takes its time to come back
		size_t at = 0;

		int next(int64_t now, int64_t openFor)
		{
			if (openFor > 30000) at = 0;
			if (now < eagerUntil) return 1000;
			const int ms = steps.empty() ? 1000 : steps[std::min(at, steps.size() - 1)];
			at++;
			return ms;
		}
	};
}
