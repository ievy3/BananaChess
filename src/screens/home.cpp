#include "app.h"
#include "game/local.h"
#include "lang.h"
#include "theme.h"
#include "ui/board_view.h"
#include "ui/tiles.h"
#include "version.h"
#include <algorithm>
#include <ctime>

namespace app
{
	namespace
	{
		class Home : public Screen
		{
		public:
			explicit Home(App& a) : Screen(a)
			{
				tiles.all = {
					{{16, 16, 300, 216}, tr("Quick game"), "", [&a] { a.go(a.accounts.now() ? seekScreen(a) : loginScreen(a)); }, 28},
					{{324, 16, 300, 216}, tr("Against the computer"), "", [&a] { a.go(a.accounts.now() ? aiScreen(a) : loginScreen(a)); }, 26},
					{{16, 356, 300, 108}, "TV", tr("Watch top games"), [&a] { a.go(tvScreen(a)); }, 24},
					{{324, 240, 300, 108}, tr("Two players"), LocalGame::kept(a.store.folder()) ? tr("Go on with the game") : tr("On this handheld"), [&a] { a.go(localScreen(a)); }, 24},
					{{324, 356, 300, 108}, tr("Settings"), "", [&a] { a.go(settingsScreen(a)); }, 22},
					{{16, 240, 300, 108}, tr("Puzzles"), tr("Find the best move"), [&a] { a.go(puzzlesScreen(a)); }, 24}};
				const SDL_Color tints[] = {tint::BRASS, tint::SEA, tint::PLUM, tint::LEAF, {}, tint::ROSE};
				const char* const art[] = {"N", "k", "", "Pp", "", "q"};
				const Icon icons[] = {Icon::Bolt, Icon::Robot, Icon::Tv, Icon::People, Icon::Gear, Icon::Puzzle};
				for (int i = 0; i < FIXED; i++) tiles.all[i].icon = icons[i];
				for (int i = 0; i < FIXED; i++) if (i != 4) { tiles.all[i].tint = tints[i]; tiles.all[i].art = art[i]; }
				arrange();
				const int first = !going.empty() ? FIXED : app.online() ? 2 : 3;
				tiles.chosen = app.homeChosen < 0 ? first : app.homeChosen < (int)tiles.all.size() ? app.homeChosen : 1;
				start = *readFen(START_FEN);
			}
			~Home() override { app.homeChosen = tiles.chosen; }
			bool events() const override { return true; }
			bool welcomes() const override { return true; }
			void press(Button b) override
			{
				if (b == Button::Start) app.go(settingsScreen(app));
				else tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void drawTop(Panel& p) override
			{
				drawHead(p, APP, app.online() ? "" : tr("No Wi-Fi"));
				if (app.online()) p.icon(Icon::Wifi, W - 44, 15, 26, theme.dim);
				BoardLook l;
				if (!going.empty()) { l.blackBelow = !going[0].white; l.last = going[0].last; }
				l.x = 300;
				l.y = 82;
				l.cell = 40;
				l.names = false;
				const Placement& b = going.empty() ? start : going[0].board;
				slide.see(b, l.last);
				drawFrame(p, l.x, l.y, 320);
				drawBoard(p, app.topPieces, b, l, &slide);
				drawCard(p, 16, 72, 256, 340);
				if (const Account& who = app.accounts.now())
				{
					p.disc(144, 122, 34, theme.accent);
					size_t one = 0;
					nextSign(who.name, one);
					std::string first = who.name.substr(0, one);
					if (first.size() == 1) first[0] = (char)toupper((unsigned char)first[0]);
					p.label(110, 98, first, 32, 68, theme.onAccent, true, 0);
					int y = 166;
					for (auto& s : p.wrap(who.name, 21, 228, 2, true)) { p.label(30, y, s, 21, 228, theme.ink, true, 0); y += 30; }
					y = std::max(y + 14, 226);
					const Ratings& r = app.accounts.ratings();
					const struct { const char* name; int n; bool guess; } KINDS[] = {{tr("Rapid"), r.rapid, r.rapidGuess}, {tr("Classical"), r.classical, r.classicalGuess}};
					for (int i = 0; i < 2; i++)
					{
						const int x = 30 + i * 118;
						p.round(x, y, 110, 78, 12, fade(theme.ink, 18));
						p.label(x + 6, y + 9, KINDS[i].name, 14, 98, theme.dim, false, 0);
						p.label(x + 6, y + 32, KINDS[i].n ? std::to_string(KINDS[i].n) + (KINDS[i].guess ? "?" : "") : "\u2013", 24, 98, theme.ink, true, 0);
					}
					y += 88;
					if (const int days = daysLeft(who, time(nullptr)); days >= 0 && days <= 14)
						for (auto& s : p.wrap(untilText(days), 15, 228, 2)) { p.label(30, y, s, 15, 228, theme.warn, false, 0); y += 23; }
				}
				else
				{
					p.logo(74, 88, 140);
					int y = 240;
					for (auto& s : p.wrap(tr("Watch the best games being played on Lichess right now."), 18, 220, 5)) { p.label(34, y, s, 18, 220, theme.ink, false, 0); y += 28; }
				}
				drawHint(p, 20, 440, tr("F + Start  Quit"), 15, 230);
				p.label(260, 440, tr("An unofficial app, not made by Lichess") + std::string("  \u00B7  v") + VERSION, 14, 364, theme.dim, false, 1);
			}
			void news() override { look(); }	// (at once: a tap that comes with the news must find the new places)
			void tick(int64_t) override { look(); }
			void look()
			{
				bool same = app.online() == online && !!app.accounts.now() == known;
				const auto now = app.games.list();
				same = same && now.size() == going.size() && std::equal(now.begin(), now.end(), going.begin(), [](const Playing& a, const Playing& b) { return a.id == b.id && a.mine == b.mine && a.board.at == b.board.at; });
				if (!same) arrange();
			}
			void drawBottom(Panel& p) override { tiles.draw(p, &app.bottomPieces); }

		private:
			// without Wi-Fi what needs none comes first; with a game that goes on, that one
			void arrange()
			{
				online = app.online();
				known = !!app.accounts.now();
				going = app.games.list();
				tiles.all.resize(FIXED);
				tiles.all[0].sub = known ? tr("Against somebody") : tr("Sign in first");
				tiles.all[1].sub = known ? tr("Levels 1 to 8") : tr("Sign in first");
				const bool more = !going.empty();
				tiles.all[online ? 0 : 3].r = {16, more ? 116 : 16, 300, more ? 156 : 216};
				tiles.all[1].r = {324, more ? 116 : 16, 300, more ? 156 : 216};
				tiles.all[5].r = {16, more ? 280 : 240, 300, more ? 88 : 108};
				tiles.all[2].r = {16, more ? 376 : 356, 300, more ? 88 : 108};
				tiles.all[online ? 3 : 0].r = {324, more ? 280 : 240, 300, more ? 88 : 108};
				tiles.all[4].r = {324, more ? 376 : 356, 300, more ? 88 : 108};
				if (more)
				{
					const Playing& g = going[0];
					std::string sub = rivalText(g) + (g.mine ? std::string("  ") + tr("Your move") : "");
					if (going.size() > 1) sub = tr("{1} games", std::to_string(going.size()));
					tiles.all.push_back({{16, 16, 608, 92}, tr("Go on"), sub, [this] { if (going.size() > 1) app.go(gamesScreen(app)); else app.enter(going[0].id); }, 24});
					tiles.all.back().with(Icon::Play).first();
				}
				tiles.chosen = std::min(tiles.chosen, (int)tiles.all.size() - 1);
				tiles.all[0].size = online ? 26 : 22;
				tiles.all[3].size = online ? 22 : 26;
				app.refresh();
			}
			static constexpr int FIXED = 6;	// the buttons that are always there
			Slide slide;
			bool online = true, known = false;
			std::vector<Playing> going;
			Tiles tiles;
			Placement start;
		};
	}
	std::unique_ptr<Screen> homeScreen(App& a) { return std::make_unique<Home>(a); }
}
