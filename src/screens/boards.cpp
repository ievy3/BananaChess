// The board's colours: each is shown with pieces on it, the one in use large on the top panel. They are the same on every board.
#include "app.h"
#include "lang.h"
#include "theme.h"
#include "ui/board_view.h"
#include "ui/game_look.h"
#include "ui/tiles.h"

namespace app
{
	namespace
	{
		class BoardPage : public Screen
		{
		public:
			explicit BoardPage(App& a) : Screen(a) { fill(); tiles.chosen = app.store.set.board; }
			void press(Button b) override
			{
				if (b == Button::B) app.go(settingsScreen(app));
				else tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void drawTop(Panel& p) override
			{
				drawHead(p, tr("Board"), "");
				static const Placement GAME = readFen("r1bqkbnr/pppp1ppp/2n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3").value_or(Placement());
				BoardLook l;
				l.x = 26;
				l.y = 76;
				l.cell = 48;
				l.last = {squareAt("f1"), squareAt("b5")};
				drawFrame(p, l.x, l.y, 384);
				drawBoard(p, app.topPieces, GAME, l);
				drawCard(p, 438, 66, 186, 404);
				p.label(450, 92, tr(BOARDS[app.store.set.board].name), 26, 162, theme.ink, true, 0);
				drawSide(p, app.topPieces, 495, 184, 30, true);
				drawSide(p, app.topPieces, 567, 184, 30, false);
				int y = 244;
				for (auto& s : p.wrap(tr("Games, puzzles and Lichess TV all have this board."), 17, 158, 8)) { p.label(452, y, s, 17, 158, theme.dim, false, 0); y += 25; }
			}
			void drawBottom(Panel& p) override
			{
				drawHead(p, tr("Board"), tr("B  Back"));
				tiles.draw(p);
				// four by three squares of each, with a move made and both sides' pieces on both colours
				static const char* const PART[] = {"kq..", ".K.n", "P..Q"};
				for (int i = 0; i < BOARD_COUNT; i++)
				{
					const BoardColors& c = BOARDS[i];
					const SDL_Rect& r = tiles.all[i].r;
					for (int s = 0; s < 12; s++)
					{
						const int x = r.x + (r.w - 4 * CELL) / 2 + s % 4 * CELL, y = r.y + 12 + s / 4 * CELL;
						const bool light = (s % 4 + s / 4) % 2 == 0, last = s == 6 || s == 7;
						p.fill(x, y, CELL, CELL, last ? light ? c.lightLast : c.darkLast : light ? c.light : c.dark);
						if (const char piece = PART[s / 4][s % 4]; piece != '.') app.bottomPieces.draw(p, piece, x, y, CELL);
					}
					p.label(r.x + 8, r.y + 152, tr(c.name), 18, r.w - 16, theme.ink, true, 0);
				}
			}

		private:
			static constexpr int CELL = 44;
			void fill()
			{
				const int chosen = tiles.chosen;
				tiles.all.clear();
				for (int i = 0; i < BOARD_COUNT; i++)
					tiles.all.push_back({{16 + i % 3 * 205, 68 + i / 3 * 202, 198, 190}, "", "", [this, i] {
						app.store.set.board = i;
						app.store.save();
						setBoard(i);
						fill();
						app.refresh();
					}, 18, app.store.set.board == i});
				tiles.chosen = chosen;
			}
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> boardScreen(App& a) { return std::make_unique<BoardPage>(a); }
}
