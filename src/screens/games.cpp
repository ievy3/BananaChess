// The games that can be gone on with, where there are several.
#include "app.h"
#include "clock.h"
#include "lang.h"
#include "theme.h"
#include "ui/board_view.h"
#include "ui/tiles.h"
#include <algorithm>

namespace app
{
	namespace
	{
		class GamesPage : public Screen
		{
		public:
			explicit GamesPage(App& a) : Screen(a) { fill(); }
			bool events() const override { return true; }
			void press(Button b) override
			{
				if (b == Button::B) { app.go(homeScreen(app)); return; }
				if (b == Button::A && bootMs() < changedAt + GUARD) return;
				tiles.press(b);
				app.top.dirty = true;
			}
			bool pointer(Pointer::Kind k, int x, int y) override 
			{
				// (a press meant for the game that was there just before doesn't open the one that has come in its place)
				if (k == Pointer::Down) deaf = bootMs() < changedAt + GUARD;
				return !deaf && tiles.pointer(k, x, y);
			}
			void news() override { fill(); }
			void tick(int64_t) override { if (count != app.games.list().size()) fill(); }
			void drawTop(Panel& p) override
			{
				drawHead(p, tr("Go on with a game"), "");
				if (tiles.chosen >= (int)list.size()) return;
				const Playing& g = list[tiles.chosen];
				BoardLook l;
				l.x = 130;
				l.y = 74;
				l.cell = 48;
				l.blackBelow = !g.white;
				l.last = g.last;
				drawFrame(p, l.x, l.y, 384);
				drawBoard(p, app.topPieces, g.board, l);
			}
			void drawBottom(Panel& p) override
			{
				drawHead(p, tr("Go on with a game"), tr("B  Back"));
				tiles.draw(p);
			}

		private:
			void fill()
			{
				const std::string was = tiles.chosen < (int)list.size() ? list[tiles.chosen].id : "";
				std::vector<std::string> before, after;
				for (auto& g : list) before.push_back(g.id);
				list = app.games.list();
				for (auto& g : list) after.push_back(g.id);
				after.resize(std::min<size_t>(after.size(), 8));
				if (!before.empty() && before != after) { tiles.cancel(); changedAt = bootMs(); }
				count = list.size();
				if (list.empty()) { app.go(homeScreen(app)); return; }
				if (list.size() > 8) list.resize(8);	// (those where it's our move come first)
				tiles.all.clear();
				tiles.chosen = 0;
				for (int i = 0; i < (int)list.size(); i++)
				{
					const Playing& g = list[i];
					if (g.id == was) tiles.chosen = i;
					tiles.all.push_back({{16 + i % 2 * 308, 72 + i / 2 * 100, 300, 92}, rivalText(g), g.timed ? tr("With a clock") : g.mine ? tr("Your move") : "", [this, id = g.id] { app.enter(id); }, 19});
					tiles.all.back().with(g.computer ? Icon::Robot : Icon::User);
				}
				app.refresh();
			}
			Tiles tiles;
			std::vector<Playing> list;
			static constexpr int GUARD = 400;
			int64_t changedAt = -GUARD;
			bool deaf = false;
			size_t count = 0;	// with those there's no room for
		};
	}
	std::unique_ptr<Screen> gamesScreen(App& a) { return std::make_unique<GamesPage>(a); }
}
