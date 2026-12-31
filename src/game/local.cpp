#include "game/local.h"
#include "applog.h"
#include "store.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <unistd.h>

namespace app
{
	static std::string file(const std::string& dir) { return dir + "/local.game"; }

	bool LocalGame::kept(const std::string& dir) { return access(file(dir).c_str(), F_OK) == 0; }

	// a FEN in the first line, the moves in the second
	LocalGame::LocalGame(const std::string& dir) : path(file(dir))
	{
		std::ifstream in(path);
		std::string fen, moves;
		if (!in) return;
		std::getline(in, fen);
		std::getline(in, moves);
		for (auto* s : {&fen, &moves}) if (!s->empty() && s->back() == '\r') s->pop_back();
		if (auto p = Position::from(fen, moves)) { pos = *p; judge(); }
		else
		{
			logf("local game: what's kept can't be read, %zu bytes; put aside", fen.size() + moves.size());
			rename(path.c_str(), (path + ".bad").c_str());
		}
	}

	void LocalGame::judge()
	{
		switch (pos.ending())
		{
		case Ending::None: break;
		case Ending::Checkmate: over(End::Checkmate, pos.whiteToMove() ? 'b' : 'w'); break;
		case Ending::Stalemate: over(End::Stalemate, 0); break;
		case Ending::Material: over(End::Material, 0); break;
		case Ending::Moves75: over(End::Moves75, 0); break;
		}
	}

	bool LocalGame::play(const std::string& uci)
	{
		if (how != End::None || !pos.play(uci)) return false;
		changed = true;
		judge();
		return true;
	}

	bool LocalGame::takeBack()
	{
		if (how != End::None || !pos.plies()) return false;
		pos = pos.before();
		return changed = true;
	}

	void LocalGame::fresh()
	{
		pos = Position();
		how = End::None;
		won = 0;
		changed = true;
	}

	bool LocalGame::save()
	{
		changed = false;
		// (nothing to go on with: over, or not begun)
		if (how != End::None || !pos.plies()) return removeWhole(path);
		return writeWhole(path, pos.fen() + "\n" + pos.moves() + "\n");
	}
}
