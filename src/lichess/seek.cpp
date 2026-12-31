#include "lichess/seek.h"
#include <algorithm>

namespace app
{
	void Seeker::begin(const Wish& w, int64_t now)
	{
		if (busy()) return;
		now_ = {w, {}, 0};
		at = Preparing;
		from = now;
		listed = renewed = false;
		tries = asked = 0;
		words.clear();
		askAt = 0;
		checkAt = now + limit();	// (and then it's given up)
		// (Lichess takes one at a time: the old one goes first)
		if (!closing && !owed) ask();
	}

	void Seeker::retire(int64_t now)
	{
		old = now_;
		old.until = now + ARMED;
		if (!withdrawing) withdraw();
		closing = true;
		closeAt = now + 2000;
	}

	void Seeker::cancel(int64_t now)
	{
		if (!busy()) return;
		if (at == Looking || at == Checking) retire(now);
		asked = 0;
		at = Off;
		// (a game of the search before this one may still be there)
		looks = 1;
		askAt = 0;
		checkAt = !closing && armed(now) ? now + 1000 : 0;
	}

	// The connection of a search that's called off. A game may have begun just before, and the events may be away: so it's looked for
	void Seeker::close(int64_t now)
	{
		closing = false;
		closeAt = 0;
		out.push_back({Act::Close, 0});
		if (old.until) old.until = now + ARMED;
		if (at == Preparing) { if (!owed) ask(); }
		else if (at == Off) { looks = 2; tries = 0; checkAt = 0; ask(); }
	}

	void Seeker::severed(int64_t now)
	{
		heard = false;
		if (at == Looking) { out.push_back({Act::Close, 0}); ended(false, now); return; }
		if (closing) { closing = false; closeAt = 0; out.push_back({Act::Close, 0}); }
		if (owed) withdraw();
		asked = 0;
		if (at == Preparing) { checkAt = now + limit(); listed = false; askAt = 0; if (!owed) ask(); }
		else if (at == Checking) checkAt = now + 5000;
		else if (armed(now)) { looks = 2; tries = 0; checkAt = now + 3000; }
	}

	void Seeker::take(const std::string& id)
	{
		game = id;
		at = Off;
		old = {};
		asked = withdrawing = 0;
		checkAt = closeAt = againAt = askAt = 0;
		closing = owed = false;
		out.push_back({Act::Close, 0});
	}

	void Seeker::games(int number, bool ok, const std::vector<Playing>& l, int64_t now)
	{
		if (!number || number != asked) return;
		asked = 0;
		if (ok)
			for (auto& g : l)
				if ((at == Checking && fits(now_, g)) || (armed(now) && fits(old, g))) { take(g.id); return; }
		if (at == Preparing)
		{
			// (what is begun once more was going well)
			if (!ok && renewed && ++tries < 5) { askAt = now + 3000; return; }
			if (!ok) { refused(0, ""); return; }
			for (auto& g : l) now_.known.insert(g.id);
			listed = true;
			tick(now);
		}
		else if (at == Checking)
		{
			// (the Wi-Fi may take a while to come back)
			if (!ok && ++tries < 5) { checkAt = now + 3000; return; }
			old = now_;
			old.until = now + ARMED;
			at = NotFound;
		}
		else if (ok ? --looks > 0 : ++tries < 10)
		{
			checkAt = now + 5000;
			if (!ok) old.until = std::max(old.until, now + 8000);
		}
	}

	void Seeker::ended(bool clean, int64_t now)
	{
		if (at != Looking) return;
		at = Checking;
		checkAt = now + 5000;
		tries = 0;
		if (clean) return;
		// (Lichess may not have noticed, and would go on looking)
		old = now_;
		old.until = now + ARMED;
		withdraw();
	}

	void Seeker::refused(long status, const std::string& why)
	{
		if (!busy()) return;
		// (one that nobody here knows of may be going on)
		if (at == Looking && status == 429 && !withdrawing)
		{
			old = now_;
			old.until = 1;	// (till it's heard of)
			withdraw();
		}
		at = Refused;
		number_ = status;
		words = why;
		asked = 0;
		checkAt = askAt = 0;
	}

	void Seeker::done(int number, bool heard, int64_t now)
	{
		if (!number || number != withdrawing) return;
		withdrawing = 0;
		if (heard)
		{
			owed = false;
			repeats = 0;
			if (old.until) old.until = now + ARMED;
		}
		else againAt = now + (3000 << std::min(repeats++, 3));
		if (closing) close(now);
		else if (at == Preparing && !owed && !listed && !asked) ask();
		else if (!busy() && !owed && old.until) { looks = 2; tries = 0; checkAt = 0; ask(); }
	}

	void Seeker::start(const Playing& g, int64_t now)
	{
		if (((at == Looking || at == Checking) && fits(now_, g)) || (armed(now) && fits(old, g))) take(g.id);
	}

	void Seeker::tick(int64_t now)
	{
		if (at == Preparing && listed && heard && !owed && !closing)
		{
			at = Looking;
			if (!renewed) from = now;
			checkAt = now_.wish.rated && !renewed ? now + RENEWED : 0;
			out.push_back({Act::Open, 0});
		}
		if (againAt && now >= againAt) withdraw();
		if (closeAt && now >= closeAt) close(now);
		if (askAt && now >= askAt && at == Preparing && !owed && !closing) ask();
		if (!checkAt || now < checkAt) return;
		checkAt = 0;
		if (at == Preparing) refused(0, "");
		else if (at == Looking && (!heard || owed)) checkAt = now + 5000;	// (not the time to give up one that goes on)
		else if (at == Looking)
		{
			retire(now);
			at = Preparing;
			listed = false;
			renewed = true;
			tries = 0;
			checkAt = now + limit();
		}
		else if (at == Checking || armed(now)) ask();
	}

	int64_t Seeker::nextTick() const
	{
		int64_t t = 0;
		for (const int64_t i : {checkAt, closeAt, againAt, askAt})
			if (i && (!t || i < t)) t = i;
		return t;
	}
}
