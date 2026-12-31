#include "lichess/games.h"
#include <algorithm>

namespace app
{
	void Games::open(int connection, int64_t now)
	{
		if (connection == seen) return;
		seen = connection;
		wholeAt = now + ALL;
		for (auto& e : all) e.old = true;
	}

	void Games::put(const Playing& g)
	{
		if (done.count(g.id)) return;
		for (auto& e : all)
			if (e.game.id == g.id) { e = {g, false}; return; }
		all.push_back({g, false});
	}

	bool Games::take(const AccountEvent& e)
	{
		if (e.kind == AccountEvent::Finish) done.insert(e.game.id);
		if (e.kind == AccountEvent::Finish) return remove(e.game.id);
		if (e.kind == AccountEvent::Start) put(e.game);
		return e.kind == AccountEvent::Start;
	}

	bool Games::remove(const std::string& id)
	{
		const size_t before = all.size();
		all.erase(std::remove_if(all.begin(), all.end(), [&](const Entry& e) { return e.game.id == id; }), all.end());
		return all.size() != before;
	}

	bool Games::tick(int64_t now)
	{
		if (!wholeAt || now < wholeAt) return false;
		wholeAt = 0;
		const size_t before = all.size();
		all.erase(std::remove_if(all.begin(), all.end(), [](const Entry& e) { return e.old; }), all.end());
		return all.size() != before;
	}

	const Playing* Games::find(const std::string& id) const
	{
		for (auto& e : all) if (e.game.id == id) return &e.game;
		return nullptr;
	}

	std::vector<Playing> Games::list() const
	{
		std::vector<Playing> l;
		for (auto& e : all) if (e.game.playable) l.push_back(e.game);
		std::stable_sort(l.begin(), l.end(), [](const Playing& a, const Playing& b) { return a.timed != b.timed ? a.timed : a.mine > b.mine; });
		return l;
	}
}
