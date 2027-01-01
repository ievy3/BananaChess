// The board's colours and the pieces: each is shown on the bottom panel, the ones in use together on the top one. Every board has them.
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
				drawHead(p, tr("Board and pieces"), "");
				static const Placement GAME = readFen("r1bqkbnr/pppp1ppp/2n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3").value_or(Placement());
				BoardLook l;
				l.x = 26;
				l.y = 76;
				l.cell = 48;
				l.last = {squareAt("f1"), squareAt("b5")};
				drawFrame(p, l.x, l.y, 384);
				drawBoard(p, app.topPieces, GAME, l);
				drawCard(p, 438, 66, 186, 404);
				p.label(450, 84, tr(BOARDS[app.store.set.board].name), 24, 162, theme.ink, true, 0);
				p.label(450, 120, tr(PIECES_NAMES[app.store.set.pieces]), 20, 162, theme.accent, true, 0);
				drawSide(p, app.topPieces, 495, 198, 30, true);
				drawSide(p, app.topPieces, 567, 198, 30, false);
				int y = 250;
				for (auto& s : p.wrap(tr("Games, puzzles and Lichess TV all have this board and these pieces."), 17, 158, 8)) { p.label(452, y, s, 17, 158, theme.dim, false, 0); y += 25; }
			}
			void drawBottom(Panel& p) override
			{
				drawHead(p, tr("Board and pieces"), tr("B  Back"));
				tiles.draw(p);
				p.label(20, 53, tr("Board"), 15, 300, theme.dim);
				p.label(20, 309, tr("Pieces"), 15, 300, theme.dim);
				// four by two squares of each board, with a move made and both sides' pieces on both colours
				static const char* const PART[] = {"kQ.n", "qK.."};
				for (int i = 0; i < BOARD_COUNT; i++)
				{
					const BoardColors& c = BOARDS[i];
					const SDL_Rect& r = tiles.all[i].r;
					for (int s = 0; s < 8; s++)
					{
						const int x = r.x + (r.w - 4 * CELL) / 2 + s % 4 * CELL, y = r.y + 6 + s / 4 * CELL;
						const bool light = (s % 4 + s / 4) % 2 == 0, last = s == 2 || s == 3;
						p.fill(x, y, CELL, CELL, last ? light ? c.lightLast : c.darkLast : light ? c.light : c.dark);
						if (const char piece = PART[s / 4][s % 4]; piece != '.') app.bottomPieces.draw(p, piece, x, y, CELL);
					}
					p.label(r.x + 6, r.y + 81, tr(c.name), 15, r.w - 12, theme.ink, true, 0);
				}
				// a knight of each side, on the board in use
				for (int i = 0; i < PIECES_COUNT; i++)
				{
					const SDL_Rect& r = tiles.all[BOARD_COUNT + i].r;
					for (int s = 0; s < 2; s++)
					{
						const int x = r.x + r.w / 2 + (s - 1) * BIG, y = r.y + 10;
						p.fill(x, y, BIG, BIG, s ? wood.light : wood.dark);
						app.bottomPieces.draw(p, s ? 'n' : 'N', x, y, BIG, 255, i);
					}
					p.label(r.x + 6, r.y + 84, tr(PIECES_NAMES[i]), 17, r.w - 12, theme.ink, true, 0);
				}
			}

		private:
			static constexpr int CELL = 38, BIG = 62;
			void fill()
			{
				const int chosen = tiles.chosen;
				tiles.all.clear();
				auto add = [this](SDL_Rect r, int& what, int to) {
					tiles.all.push_back({r, "", "", [this, &what, to] {
						what = to;
						app.store.save();
						setBoard(app.store.set.board);
						piecesNow = app.store.set.pieces;
						fill();
						app.refresh();
					}, 18, what == to});
				};
				for (int i = 0; i < BOARD_COUNT; i++) add({16 + i % 3 * 205, 82 + i / 3 * 114, 198, 108}, app.store.set.board, i);
				for (int i = 0; i < PIECES_COUNT; i++) add({16 + i * 154, 338, 146, 118}, app.store.set.pieces, i);
				tiles.chosen = chosen;
			}
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> boardScreen(App& a) { return std::make_unique<BoardPage>(a); }
}
