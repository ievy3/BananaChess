#include "lichess/api.h"
#include "clock.h"
#include "lichess/stream.h"
#include <algorithm>
#include <chrono>
#include <thread>

namespace app
{
	std::string bearer(const std::string& token) { return "Authorization: Bearer " + token; }

	bool nap(Http& h, int64_t until)
	{
		while (!h.stopped() && bootMs() < until) std::this_thread::sleep_for(std::chrono::milliseconds(50));
		return !h.stopped();
	}

	HttpResult ask(Http& h, const Request& q)
	{
		while (const int64_t r = restUntil())
			if (q.cut() || !nap(h, std::min(r, bootMs() + 200))) return {};
		HttpResult r = h.send(q);
		if (r.status == 429) rest(60000);
		return r;
	}
}
