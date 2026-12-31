#include "lichess/events.h"
#include "json.h"
#include <algorithm>

namespace app
{
	namespace
	{
		int seconds(const Json& j)
		{
			return j.type == Json::Number && j.number >= 0 && j.number < 1e7 ? (int)j.number : -1;
		}
		int64_t ms(const Json& j) { return j.type == Json::Number && j.number > 0 ? (int64_t)std::min(j.number, 1e12) : 0; }
		int small(const Json& j) { return j.type == Json::Number && j.number > 0 && j.number < 1e5 ? (int)j.number : 0; }

		std::optional<int> change(const Json& j) { if (j.type == Json::Number && j.number > -5000 && j.number < 5000) return (int)j.number; return {}; }

		GameSide side(const Json& j)
		{
			GameSide s;
			s.id = j["id"].str();
			s.name = j["name"].str();
			s.title = j["title"].str();
			s.rating = small(j["rating"]);
			s.guess = j["provisional"].boolean;
			s.computer = small(j["aiLevel"]);
			s.change = change(j["ratingDiff"]);
			return s;
		}
		GameState state(const Json& j)
		{
			GameState s;
			s.moves = j["moves"].str();
			s.status = j["status"].str();
			s.winner = j["winner"].str();
			s.white = ms(j["wtime"]);
			s.black = ms(j["btime"]);
			s.whiteDraw = j["wdraw"].boolean;
			s.blackDraw = j["bdraw"].boolean;
			s.whiteBack = j["wtakeback"].boolean;
			s.blackBack = j["btakeback"].boolean;
			const Json& first = j["expiration"];
			if (first.type == Json::Object) s.firstMs = std::max<int64_t>(0, ms(first["millisToMove"]) - ms(first["idleMillis"]));
			return s;
		}
		std::optional<Playing> playing(const Json& g)
		{
			Playing p;
			p.id = g["gameId"].str();
			if (!goodGameId(p.id)) return {};
			p.white = g["color"].str() != "black";
			p.mine = g["isMyTurn"].boolean;
			const std::string& source = g["source"].str();
			p.computer = source == "ai";
			p.lobby = source == "lobby" || source == "pool";
			p.level = small(g["opponent"]["ai"]);
			p.rival = g["opponent"]["username"].str();
			p.rating = small(g["opponent"]["rating"]);
			p.speed = g["speed"].str();
			p.rated = g["rated"].boolean;
			// "correspondence" is one without clocks, or, where time is left, one with days for each move: not for this app
			const bool left = g["secondsLeft"].type == Json::Number, slow = p.speed == "correspondence";
			p.timed = left && !slow;
			// (the list of games says nothing about "compat")
			p.playable = (g["compat"].type != Json::Object || g["compat"]["board"].boolean) && g["variant"]["key"].str() == "standard" && !(left && slow);
			if (const auto b = readFen(g["fen"].str())) p.board = *b;
			p.last = readLastMove(p.board, g["lastMove"].str());
			return p;
		}
	}

	std::optional<TvEvent> readTv(std::string_view line)
	{
		bool ok = false;
		const Json j = Json::parse(std::string(line), &ok);
		if (!ok) return {};
		const std::string& t = j["t"].str();
		const Json& d = j["d"];
		TvEvent e;
		if (t == "featured") e.kind = TvEvent::Game;
		else if (t != "fen") return {};
		const auto board = readFen(d["fen"].str());
		if (!board) return {};
		e.board = *board;
		if (e.kind == TvEvent::Move)
		{
			e.last = readLastMove(e.board, d["lm"].str());
			e.whiteClock = seconds(d["wc"]);
			e.blackClock = seconds(d["bc"]);
			return e;
		}
		e.id = d["id"].str();
		e.blackBelow = d["orientation"].str() == "black";
		for (auto& p : d["players"].items)
		{
			TvPlayer& to = p["color"].str() == "black" ? e.black : e.white;
			to.name = p["user"]["name"].str();
			to.title = p["user"]["title"].str();
			to.rating = (int)p["rating"].integer();
			to.computer = (int)p["ai"].integer();
		}
		return e;
	}

	std::optional<GameEvent> readGame(std::string_view line)
	{
		bool ok = false;
		const Json j = Json::parse(std::string(line), &ok);
		if (!ok || j.type != Json::Object) return {};
		GameEvent e;
		const std::string& type = j["type"].str();
		if (type == "gameState") { e.kind = GameEvent::State; e.state = state(j); }
		else if (type == "gameFull")
		{
			e.kind = GameEvent::Full;
			e.id = j["id"].str();
			e.variant = j["variant"]["key"].str();
			e.fen = j["initialFen"].str();
			e.white = side(j["white"]);
			e.black = side(j["black"]);
			e.rated = j["rated"].boolean;
			e.timed = j["clock"].type == Json::Object;
			e.initial = ms(j["clock"]["initial"]);
			e.increment = ms(j["clock"]["increment"]);
			e.state = state(j["state"]);
		}
		else if (type == "opponentGone")
		{
			e.kind = GameEvent::Gone;
			e.gone = j["gone"].boolean;
			// (rounded down there: claimed too early, it's refused)
			const int64_t n = std::max(0, seconds(j["claimWinInSeconds"]));
			e.claimMs = n ? 1000 * (n + 1) : 0;
			return e;
		}
		// (without a status nobody knows whether it goes on)
		if (e.kind != GameEvent::Other && e.state.status.empty()) return {};
		return e;
	}

	bool goodGameId(const std::string& s)
	{
		return s.size() == 8 && s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789") == s.npos;
	}

	std::optional<AccountEvent> readAccountEvent(std::string_view line)
	{
		bool ok = false;
		const Json j = Json::parse(std::string(line), &ok);
		if (!ok || j.type != Json::Object) return {};
		AccountEvent e;
		const std::string& type = j["type"].str();
		if (type != "gameStart" && type != "gameFinish") return e;
		const Json& g = j["game"];
		const auto p = playing(g);
		if (!p) return {};
		e.game = *p;
		e.kind = type == "gameStart" ? AccountEvent::Start : AccountEvent::Finish;
		e.change = change(g["ratingDiff"]);
		return e;
	}

	std::optional<std::vector<Playing>> readPlayingList(const std::string& body)
	{
		bool ok = false;
		const Json j = Json::parse(body, &ok);
		if (!ok || j["nowPlaying"].type != Json::Array) return {};
		std::vector<Playing> l;
		for (auto& g : j["nowPlaying"].items) if (auto p = playing(g)) l.push_back(*p);
		return l;
	}
}
