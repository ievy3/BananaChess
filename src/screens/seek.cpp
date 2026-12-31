// A game against somebody on Lichess: how long, for the rating or not; then the wait for an opponent, which App::seeker does.
#include "app.h"
#include "lang.h"
#include "theme.h"
#include "ui/tiles.h"
#include <algorithm>
#include <cmath>

namespace app
{
	const Wish SEEK_TIMES[4] = {{10, 0}, {10, 5}, {15, 10}, {30, 0}};

	namespace
	{
		constexpr int BEGIN = 6;	// its tile, after the 4 times and the 2 kinds
		std::string timeOf(int i) { return std::to_string(SEEK_TIMES[i].minutes) + "+" + std::to_string(SEEK_TIMES[i].increment); }

		class Seek : public Screen
		{
		public:
			Seek(App& a, bool now) : Screen(a)
			{
				fill();
				tiles.chosen = BEGIN;
				if (now) start();
			}
			~Seek() override { app.seekCancel(); }	// (nothing to it once a game is found)
			bool events() const override { return true; }
			bool welcomes() const override { return !app.seeker.busy(); }
			void press(Button b) override
			{
				if ((b == Button::A || b == Button::B) && bootMs() < changedAt + GUARD) return;
				if (b == Button::B) { if (app.seeker.busy()) stop(); else app.go(homeScreen(app)); return; }
				tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override
			{
				if (k == Pointer::Down) deaf = bootMs() < changedAt + GUARD;
				return !deaf && tiles.pointer(k, x, y);
			}
			// (a game that begins with the lid shut would be lost without anybody seeing it)
			void lid(bool closed) override
			{
				if (!closed || !app.seeker.busy()) return;
				stop();
				problem = tr("The search was ended because the lid was shut.");
			}
			void tick(int64_t now) override
			{
				if (!app.accounts.now()) { app.go(homeScreen(app)); return; }
				const auto phase = app.seeker.phase();
				const int left = waitS(now), s = app.seeker.busy() ? (int)((now - app.seeker.since()) / 1000) : 0;
				if (phase == was && left == shownLeft && s == shownS) return;
				if (phase != was)
				{
					if (phase == Seeker::NotFound) problem = tr("No opponent was found. Try again, or another kind of game.");
					else if (phase == Seeker::Refused)
					{
						const long status = app.seeker.status();
						if (!status) problem = tr("Lichess can't be reached. Check the Wi-Fi.");
						else if (status == 429) problem = tr("Lichess asks for a pause: {1} s", "60");
						else problem = tr("Lichess refused ({1}).", std::to_string(status)) + (app.seeker.why().empty() ? "" : " " + app.seeker.why());
					}
				}
				was = phase;
				shownLeft = left;
				shownS = s;
				fill();
				app.refresh();
			}
			void drawTop(Panel& p) override
			{
				const auto& set = app.store.set;
				const bool busy = app.seeker.busy();
				drawHead(p, busy ? tr("Looking for an opponent") : tr("Quick game"), app.online() ? "" : tr("No Wi-Fi"));
				drawCard(p, 16, 72, 608, 186);
				if (busy)
				{
					// a ring of dots that goes round, and in it how long it has been
					const int step = (int)(bootMs() / 90 % 16);
					for (int i = 0; i < 16; i++)
					{
						const double a = i * 6.283185 / 16;
						const int late = (step - i + 16) % 16;
						p.disc(118 + (int)std::lround(70 * std::sin(a)), 165 - (int)std::lround(70 * std::cos(a)), late < 4 ? 6 : 5, fade(theme.accent, std::max(40, 255 - late * 26)));
					}
					char b[32];
					snprintf(b, sizeof b, "%d:%02d", shownS / 60, shownS % 60);
					p.label(64, 142, b, 30, 108, theme.ink, true, 0);
					p.again = 90;
				}
				else
				{
					p.disc(118, 165, 66, fade(theme.accent, 34));
					p.icon(Icon::Clock, 70, 117, 96, theme.accent);
				}
				p.label(216, 88, timeOf(set.seekTime), 56, 392, theme.ink, true);
				const std::string kind = set.seekRated ? tr("Rated") : tr("Casual");
				const int w = std::min(380, p.width(kind, 19, true) + 58);
				p.round(216, 188, w, 42, 21, theme.accent, theme.accentLow);
				p.icon(set.seekRated ? Icon::Trophy : Icon::Cup, 228, 196, 26, theme.onAccent);
				p.label(260, 194, kind, 19, w - 56, theme.onAccent, true);
				int y = 280;
				auto say = [&](const std::string& s, SDL_Color c, Icon i) {
					p.icon(i, 28, y, 26, c);
					for (auto& l : p.wrap(s, 18, 540, 3)) { p.label(68, y, l, 18, 544, c); y += 27; }
					y += 12;
				};
				if (!problem.empty()) say(problem, theme.warn, Icon::Info);
				say(set.seekRated ? tr("You are paired with somebody of about your strength. The result changes your rating.") : tr("It begins once somebody looks for the same kind of game. That can take long."), theme.dim, Icon::People);
				say(tr("The clock runs on while the handheld sleeps or its lid is shut."), theme.ink, Icon::Clock);
			}
			void drawBottom(Panel& p) override
			{
				fill();
				const bool busy = app.seeker.busy();
				drawHead(p, busy ? tr("Looking for an opponent") : tr("New game"), busy ? tr("B  Stop") : tr("B  Back"));
				if (busy)
				{
					app.bottomPieces.draw(p, 'N', 270, 66, 100);
					p.label(16, 178, tr("The board comes up by itself."), 21, W - 32, theme.ink, true, 0);
				}
				else
				{
					p.label(20, 66, tr("Time"), 16, 300, theme.dim);
					p.label(20, 206, tr("Kind"), 16, 300, theme.dim);
				}
				tiles.draw(p);
			}

		private:
			int waitS(int64_t now) const
			{
				const int64_t t = std::max(app.mayStart(now), restUntil());
				return t > now ? (int)((t - now + 999) / 1000) : 0;
			}
			void fill()
			{
				int chosen = tiles.chosen;
				// (the button under the finger is another one now)
				if (app.seeker.busy() != filled)
				{
					filled = !filled;
					changedAt = bootMs();
					tiles.cancel();
					chosen = filled ? 0 : BEGIN;
				}
				auto& s = app.store.set;
				std::vector<Tile> all;
				if (app.seeker.busy()) {
					all.push_back({{16, 250, 608, 120}, tr("Stop looking"), "", [this] { stop(); }, 24});
					all.back().with(Icon::Close);
				}
				else
				{
					auto changed = [this] { app.store.save(); problem.clear(); app.refresh(); };
					for (int i = 0; i < 4; i++) all.push_back({{16 + i * 154, 94, 146, 96}, timeOf(i), "", [&s, i, changed] { s.seekTime = i; changed(); }, 26, s.seekTime == i});
					all.push_back({{16, 234, 300, 110}, tr("Casual"), tr("Without a rating"), [&s, changed] { s.seekRated = false; changed(); }, 22, !s.seekRated});
					all.back().with(Icon::Cup);
					all.push_back({{324, 234, 300, 110}, tr("Rated"), tr("Found sooner"), [&s, changed] { s.seekRated = true; changed(); }, 22, s.seekRated});
					all.back().with(Icon::Trophy);
					const int left = waitS(bootMs());
					all.push_back({{16, 368, 608, 96}, tr("Begin"), left ? tr("You can begin in {1} s", std::to_string(left)) : std::string(), [this] { start(); }, 26, false, left > 0});
					all.back().first();
				}
				tiles.all = std::move(all);
				tiles.chosen = std::min(chosen, (int)tiles.all.size() - 1);
			}
			void start()
			{
				if (app.seeker.busy() || waitS(bootMs())) return;
				problem.clear();
				if (!app.online()) problem = tr("Lichess can't be reached. Check the Wi-Fi.");
				else
				{
					Wish w = SEEK_TIMES[app.store.set.seekTime];
					w.rated = app.store.set.seekRated;
					app.seek(w);
				}
				app.refresh();
			}
			void stop() { app.seekCancel(); app.refresh(); }

			static constexpr int GUARD = 400;
			Tiles tiles;
			bool filled = false, deaf = false;	// filled: with the buttons of a search that goes on
			int64_t changedAt = -GUARD;	// when they were changed for the others
			std::string problem;
			Seeker::Phase was = app.seeker.phase();	// (how an earlier search ended is no news)
			int shownLeft = 0, shownS = 0;
		};
	}
	std::unique_ptr<Screen> seekScreen(App& a, bool start) { return std::make_unique<Seek>(a, start); }
}
