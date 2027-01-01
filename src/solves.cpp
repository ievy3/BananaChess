#include "solves.h"
#include "applog.h"
#include "clock.h"
#include "json.h"
#include "store.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace app
{
	namespace
	{
		constexpr size_t MOST = 200, AT_ONCE = 50;	// kept; told in one request
		bool plain(const std::string& s)
		{
			return !s.empty() && s.size() <= 40 && std::all_of(s.begin(), s.end(), [](unsigned char c) { return c < 128 && (isalnum(c) || c == '_' || c == '-'); });
		}
	}

	std::optional<Glicko> readGlicko(const std::string& text)
	{
		const Json j = Json::parse(text);
		const Json& g = j["glicko"];
		if (g["rating"].type != Json::Number || !(g["rating"].number >= 1 && g["rating"].number < 10000)) return {};
		return Glicko{(int)std::lround(g["rating"].number), g["provisional"].boolean};
	}

	void Solves::start(const std::string& d, Send s, std::function<void(int, bool)> r, std::function<void()> b)
	{
		dir = d;
		send = std::move(s);
		rating = std::move(r);
		barred = std::move(b);
		std::ifstream in(dir + "/solves.conf");
		kept = !!in;
		if (!std::getline(in, owner) || !plain(owner)) { owner.clear(); return; }
		for (std::string l; std::getline(in, l) && left.size() < MOST;)
		{
			std::istringstream f(l);
			One o;
			int win = -1, rated = -1;
			if (!(f >> o.id >> o.angle >> win >> rated) || !plain(o.id) || !plain(o.angle) || win < 0 || win > 1 || rated < 0 || rated > 1) continue;
			o.win = win;
			o.rated = rated;
			if (known.insert(o.id).second) left.push_back(o);
		}
	}

	void Solves::belongTo(const std::string& who)
	{
		if (who == owner) return;
		owner = who;
		left.clear();
		known.clear();
		changes.clear();
		sending = false;
		sendAt = fails = 0;
		changed = kept;
		turn++;
	}

	bool Solves::add(const std::string& who, const One& o)
	{
		if (!plain(who) || !plain(o.id)) return false;
		belongTo(who);
		if (!known.insert(o.id).second) return false;
		left.push_back(o);
		if (left.size() > MOST && !sending) left.pop_front();
		changed = true;
		keepAt = bootMs() + 2000;
		return true;
	}

	bool Solves::waiting(const std::string& id) const { return std::any_of(left.begin(), left.end(), [&](const One& o) { return o.id == id; }); }

	std::string Solves::body(const std::deque<One>& all, size_t n)
	{
		std::string s;
		for (size_t i = 0; i < n && i < all.size(); i++)
			s += std::string(i ? "," : "") + "{\"id\":\"" + all[i].id + "\",\"win\":" + (all[i].win ? "true" : "false") + ",\"rated\":" + (all[i].rated ? "true" : "false") + "}";
		return "{\"solutions\":[" + s + "]}";
	}

	void Solves::tick(int64_t now, const std::string& who)
	{
		if (who.empty()) return;
		belongTo(who);
		if (sending || left.empty() || now < sendAt) return;
		// (how much one counts depends on whether its kind was known)
		size_t n = 1;
		while (n < left.size() && n < AT_ONCE && left[n].angle == left[0].angle) n++;
		sending = true;
		send("/api/puzzle/batch/" + left[0].angle + "?nb=0", body(left, n), [this, n, t = turn](const HttpResult& r) { if (t == turn) answer(r, n); });
	}

	void Solves::answer(const HttpResult& r, size_t n)
	{
		sending = false;
		logf("puzzle: %zu told to Lichess: %ld %s", n, r.status, r.error.c_str());
		if (r.status == 403) { left.clear(); save(); barred(); return; }
		if (!r.status || r.status == 401 || r.status == 429 || r.status >= 500)
		{
			sendAt = bootMs() + (r.status ? 60000 : std::min(60000, 5000 << std::min(fails++, 4)));
			return;
		}
		fails = 0;
		if (r.ok())
		{
			const Json j = Json::parse(r.body);
			for (const Json& one : j["rounds"].items)
				if (one["ratingDiff"].type == Json::Number) changes[n == 1 ? left[0].id : one["id"].str()] = (int)one["ratingDiff"].integer();
			if (const auto g = readGlicko(r.body)) rating(g->rating, g->guess);
		}
		left.erase(left.begin(), left.begin() + std::min(n, left.size()));	// (refused for what it is: it would be again)
		changed = kept || !left.empty();
	}

	void Solves::save()
	{
		const std::string path = dir + "/solves.conf";
		changed = false;
		if (left.empty()) { if (kept) kept = !removeWhole(path); return; }
		std::string s = owner + "\n";
		for (const One& o : left) s += o.id + " " + o.angle + (o.win ? " 1" : " 0") + (o.rated ? " 1" : " 0") + "\n";
		if (writeWhole(path, s)) { kept = true; return; }
		changed = true;	// (the card takes nothing now)
		keepAt = bootMs() + 60000;
	}
}
