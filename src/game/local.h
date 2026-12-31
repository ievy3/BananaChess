#pragma once
#include "chess/rules.h"
#include <string>

namespace app
{
	// A game two people play on this handheld, by turns. Kept in local.game till it's over, so it goes on after the power was out.
	class LocalGame
	{
	public:
		enum class End { None, Checkmate, Stalemate, Material, Moves75, Agreed, Resigned };
		explicit LocalGame(const std::string& stateDir);	// goes on with the one that's kept, if there's one
		static bool kept(const std::string& stateDir);
		const Position& position() const { return pos; }
		End end() const { return how; }
		char winner() const { return won; }	// 'w', 'b'; 0: nobody (yet)
		bool play(const std::string& uci);
		bool takeBack();
		void draw() { if (how == End::None) over(End::Agreed, 0); }
		void resign() { if (how == End::None) over(End::Resigned, pos.whiteToMove() ? 'b' : 'w'); }	// whoever's turn it is
		void fresh();
		bool unsaved() const { return changed; }
		bool save();	// false: the card can't be written to

	private:
		void over(End e, char winner) { how = e; won = winner; changed = true; }
		void judge();
		std::string path;
		Position pos;
		End how = End::None;
		char won = 0;
		bool changed = false;
	};
}
