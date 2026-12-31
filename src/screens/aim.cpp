// How well a finger finds a square of this board: a hundred to be tapped. By the misses one can tell whether to be asked before
// each move.
#include "app.h"
#include "applog.h"
#include "clock.h"
#include "lang.h"
#include "theme.h"
#include "ui/board_view.h"
#include "ui/tiles.h"
#include <cmath>
#include <cstdlib>
#include <random>

namespace app
{
	namespace
	{
		constexpr int ALL = 100;

		class Aim : public Screen
		{
		public:
			explicit Aim(App& a) : Screen(a), chance(std::random_device()()) { begin(); }
			void press(Button b) override
			{
				if (b == Button::B) app.go(settingsScreen(app));
				else if (b == Button::A && done == ALL) begin();
			}
			bool pointer(Pointer::Kind k, int x, int y) override
			{
				if (k == Pointer::Down) { downX = x; downY = y; }
				if (band.pointer(k, x, y)) return true;
				// (just beside the board is a miss like any other; the buttons aren't meant for the pawn)
				const int edge = band.all[0].r.x;
				if (k != Pointer::Up || done == ALL || x >= edge || downX >= edge) return false;
				// as a tap on the board counts: down and up on the same square
				constexpr int C = BoardInput::CELL;
				auto square = [](int px, int py) { return px >= BoardInput::SIZE ? -1 : (7 - py / C) * 8 + px / C; };
				const int at = square(x, y), from = square(downX, downY);
				const int dx = x - (want % 8 * C + C / 2), dy = y - ((7 - want / 8) * C + C / 2);
				if (at != want || from != want) { missed++; if (at == from) wrong++; }
				sumX += dx;
				sumY += dy;
				if (++done < ALL) next();
				else logf("aim: %d taps, %d missed, %d of them on another square; off by %+.1f %+.1f units on average", done, missed, wrong, sumX / done, sumY / done);
				app.refresh();
				return true;
			}
			void drawTop(Panel& p) override
			{
				drawHead(p, tr("Touch check"), "");
				int y = 90;
				auto say = [&](const std::string& s, int size, SDL_Color c, bool bold) {
					for (auto& l : p.wrap(s, size, 600, 4)) { p.text(20, y, l, size, c, bold); y += size * 3 / 2; }
					y += 14;
				};
				say(tr("Tap the pawn on the bottom screen, as you would in a game. It moves on 100 times."), 20, theme.ink, false);
				say(tr("{1} of 100", std::to_string(done)), 40, theme.accent, true);
				say(tr("Missed: {1}", std::to_string(missed)), 26, theme.ink, true);
				if (done == ALL)
					say(missed < 2 ? tr("You can do without being asked before each move.") : tr("Better be asked before each move. It's in the settings."), 20, theme.ink, false);
			}
			void drawBottom(Panel& p) override
			{
				Placement b;
				if (done < ALL) b.at[want] = 'P';
				BoardLook l;
				l.names = false;
				if (done < ALL) l.last.to = want;
				drawBoard(p, app.bottomPieces, b, l);
				for (auto& t : band.all) t.small = true;
				band.all[0].icon = Icon::Again;
				band.all[1].icon = Icon::Left;
				band.draw(p);
			}

		private:
			void begin()
			{
				done = missed = wrong = 0;
				sumX = sumY = 0;
				next();
				band = {};
				band.chosen = -1;
				band.all = {{{486, 304, 148, 72}, tr("Again"), "", [this] { begin(); }, 18}, {{486, 392, 148, 72}, tr("Back"), "", [this] { app.go(settingsScreen(app)); }, 18}};
				app.refresh();
			}
			void next()
			{
				const int was = want;
				while (want == was) want = (int)(chance() % 64);
			}
			std::mt19937 chance;
			Tiles band;
			int want = -1, done = 0, missed = 0, wrong = 0, downX = 0, downY = 0;
			double sumX = 0, sumY = 0;
		};
	}
	std::unique_ptr<Screen> aimScreen(App& a) { return std::make_unique<Aim>(a); }
}
