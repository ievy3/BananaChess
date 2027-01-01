#include "chess/puzzle.h"
#include "json.h"
#include <sstream>

namespace app
{
	std::optional<Puzzle> Puzzle::read(const std::string& text) { return from(Json::parse(text)); }

	std::vector<Puzzle> Puzzle::readAll(const std::string& text)
	{
		std::vector<Puzzle> all;
		const Json j = Json::parse(text);
		for (const Json& one : j["puzzles"].items) if (auto p = from(one)) all.push_back(std::move(*p));
		return all;
	}

	std::optional<Puzzle> Puzzle::from(const Json& j)
	{
		const Json &about = j["puzzle"], &solution = about["solution"];
		const auto game = Position::fromSan(j["game"]["pgn"].str());
		// (the game goes as far as the other side's move that gives the chance)
		if (!game || !game->plies() || (long long)game->plies() != about["initialPly"].integer() + 1 || about["id"].str().empty()) return {};
		if (const std::string& fen = about["fen"].str(); !fen.empty())
			if (const auto b = readFen(fen); !b || b->at != game->now().board.at || b->whiteToMove != game->whiteToMove()) return {};
		Puzzle p;
		p.first = p.pos = *game;
		p.before = game->plies();
		p.white = game->whiteToMove();
		p.id = about["id"].str();
		p.rating = (int)about["rating"].integer();
		p.plays = about["plays"].integer();
		// (played through once: all of it is legal, and written as this app writes moves)
		Position all = *game;
		for (const Json& m : solution.items) if (!all.play(m.str())) return {};
		std::istringstream moves(all.moves());
		std::string m;
		for (size_t i = 0; moves >> m; i++) if (i >= p.before) p.line.push_back(m);
		if (p.line.size() % 2 == 0 && !p.line.empty()) p.line.pop_back();
		if (p.line.empty()) return {};
		return p;
	}

	Puzzle::Try Puzzle::play(const std::string& uci)
	{
		if (solved() || at % 2) return Wrong;
		Position next = pos;
		if (!next.play(uci)) return Wrong;
		// (where there are several ways to mate, each of them is right)
		const bool mates = next.ending() == Ending::Checkmate;
		if (!mates && uci != line[at]) { wrong++; return Wrong; }
		pos = std::move(next);
		at = mates ? line.size() : at + 1;
		return solved() ? Solved : Right;
	}

	bool Puzzle::answer() { return answers() && show(); }

	bool Puzzle::show()
	{
		if (solved() || !pos.play(line[at])) return false;
		at++;
		return true;
	}

	void Puzzle::again()
	{
		pos = first;
		at = 0;
		wrong = 0;
	}
}
