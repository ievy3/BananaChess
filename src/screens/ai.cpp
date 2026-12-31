// A game against Lichess's computer: how strong, with which clocks, which side. What was chosen last is there again.
#include "app.h"
#include "json.h"
#include "lang.h"
#include "theme.h"
#include "ui/game_look.h"
#include "ui/tiles.h"
#include <algorithm>
#include <set>

namespace app
{
	namespace
	{
		const struct { const char *name, *form; } TIMES[] = {{N_("No clock"), ""}, {"5+3", "&clock.limit=300&clock.increment=3"}, {"15+10", "&clock.limit=900&clock.increment=10"}};
		const struct { const char *name, *form; } COLORS[] = {{N_("White"), "white"}, {N_("Either"), "random"}, {N_("Black"), "black"}};
		constexpr int START = 14;	// its tile, after the 8 levels, 3 times and 3 colours

		class Ai : public Screen
		{
		public:
			Ai(App& a, bool now) : Screen(a)
			{
				fill();
				tiles.chosen = START;
				if (now) start();
			}
			bool events() const override { return true; }
			bool welcomes() const override { return !busy; }
			void press(Button b) override
			{
				if (b == Button::B) app.go(homeScreen(app));
				else if (!busy) tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return !busy && tiles.pointer(k, x, y); }
			// the answer may be lost and the game begun all the same: then it's heard of here
			void news() override
			{
				if (!sent || busy) return;	// (the answer says it best)
				for (auto& g : app.games.list())
					if (!before.count(g.id) && g.level == level && g.timed == timed) { sent = false; app.sound(Sounds::Begin); app.enter(g.id); return; }
			}
			void tick(int64_t now) override
			{
				const int left = waitS(now);
				if (left != shownLeft) { shownLeft = left; app.refresh(); }
				if (!app.accounts.now()) app.go(homeScreen(app));
			}
			void drawTop(Panel& p) override
			{
				const auto& set = app.store.set;
				drawHead(p, tr("Against the computer"), app.online() ? "" : tr("No Wi-Fi"));
				drawCard(p, 16, 72, 608, 186);
				// (the stronger, the more a piece is worth)
				p.disc(118, 165, 74, board::DARK);
				p.ring(44, 91, 148, 148, 74, 4, board::FRAME);
				app.topPieces.draw(p, "PPNNBRQK"[std::clamp(set.aiLevel, 1, 8) - 1], 58, 102, 120);
				p.label(216, 84, tr("Level {1}", std::to_string(set.aiLevel)), 44, 392, theme.ink, true);
				for (int i = 0; i < 8; i++) p.round(218 + i * 48, 158, 40, 9, 4, i < set.aiLevel ? theme.accent : fade(theme.ink, 40));
				p.icon(set.aiTime ? Icon::Clock : Icon::NoClock, 218, 190, 26, theme.accent);
				const int x = p.label(252, 189, tr(TIMES[set.aiTime].name), 19, 150, theme.ink, true) + 24;
				const std::string sides = set.aiColor == 0 ? "K" : set.aiColor == 2 ? "k" : "Kk";
				for (size_t i = 0; i < sides.size(); i++) drawSide(p, app.topPieces, x + 15 + (int)i * 22, 203, 15, sides[i] == 'K');
				const int at = x + 38 + ((int)sides.size() - 1) * 22;
				p.label(at, 189, tr(COLORS[set.aiColor].name), 19, 612 - at, theme.ink, true);
				int y = 280;
				auto say = [&](const std::string& s, SDL_Color c, Icon i) {
					p.icon(i, 28, y, 26, c);
					for (auto& l : p.wrap(s, 18, 540, 3)) { p.label(68, y, l, 18, 544, c); y += 27; }
					y += 12;
				};
				if (!problem.empty()) say(problem, theme.warn, Icon::Info);
				else say(tr("Lichess's computer plays. The game doesn't count for your rating, and moves can be taken back."), theme.dim, Icon::Robot);
				if (set.aiTime) say(tr("The clock runs on while the handheld sleeps or its lid is shut."), theme.ink, Icon::Clock);
			}
			void drawBottom(Panel& p) override
			{
				fill();
				drawHead(p, busy ? tr("Starting the game") : tr("New game"), tr("B  Back"));
				p.label(20, 62, tr("Level"), 16, 300, theme.dim);
				p.label(20, 166, tr("Time"), 16, 300, theme.dim);
				p.label(20, 270, tr("Your side"), 16, 300, theme.dim);
				tiles.draw(p, &app.bottomPieces);
			}

		private:
			void fill()
			{
				const int chosen = tiles.chosen;
				auto& s = app.store.set;
				std::vector<Tile> all;
				auto set = [this](int& what, int to) { return [this, &what, to] { if (what != to) { what = to; app.store.save(); } problem.clear(); app.refresh(); }; };
				for (int i = 0; i < 8; i++) all.push_back({{16 + i * 77, 90, 69, 68}, std::to_string(i + 1), "", set(s.aiLevel, i + 1), 26, s.aiLevel == i + 1});
				for (int i = 0; i < 3; i++) all.push_back({{16 + i * 206, 194, 196, 68}, tr(TIMES[i].name), "", set(s.aiTime, i), 20, s.aiTime == i});
				for (int i = 0; i < 3; i++) all.push_back({{16 + i * 206, 298, 196, 68}, tr(COLORS[i].name), "", set(s.aiColor, i), 20, s.aiColor == i});
				for (int i = 0; i < 3; i++) all[all.size() - 3 + i].art = i == 0 ? "K" : i == 1 ? "Kk" : "k";
				const int left = waitS(bootMs());
				all.push_back({{16, 382, 608, 84}, busy ? tr("Just a moment") : tr("Begin"), left ? tr("You can begin in {1} s", std::to_string(left)) : std::string(), [this] { start(); }, 26, false, busy || left > 0});
				all.back().first();
				tiles.all = std::move(all);
				tiles.chosen = chosen;
			}
			int waitS(int64_t now) const { const int64_t t = app.mayStart(now); return t ? (int)((t - now + 999) / 1000) : 0; }

			void start()
			{
				if (busy || waitS(bootMs())) return;
				problem.clear();
				if (!app.online()) { problem = tr("Lichess can't be reached. Check the Wi-Fi."); app.refresh(); return; }
				if (const int64_t r = restUntil()) { problem = tr("Lichess asks for a pause: {1} s", std::to_string((r - bootMs() + 999) / 1000)); app.refresh(); return; }
				before.clear();
				for (auto& g : app.games.list()) before.insert(g.id);
				level = app.store.set.aiLevel;
				timed = app.store.set.aiTime != 0;
				busy = sent = true;
				app.started();
				const auto& s = app.store.set;
				app.lichess("POST", "/api/challenge/ai", "level=" + std::to_string(s.aiLevel) + "&color=" + COLORS[s.aiColor].form + TIMES[s.aiTime].form, mine([this](const HttpResult& r) { answer(r); }));
				app.refresh();
			}
			void answer(const HttpResult& r)
			{
				if (!sent) return;	// (it's being gone to already)
				busy = false;
				app.refresh();
				const std::string id = r.ok() ? Json::parse(r.body)["id"].str() : "";
				if (goodGameId(id)) { sent = false; app.sound(Sounds::Begin); app.enter(id); return; }
				const std::string why = apiError(r.body);
				if (!r.status || r.ok())
				{
					problem = tr("Lichess didn't answer. If the game has begun after all, it will be here in a moment.");
					news();	// (it may have been heard of already)
				}
				else
				{
					sent = false;
					if (r.status == 429) problem = tr("Lichess asks for a pause: {1} s", "60");
					else problem = tr("Lichess refused ({1}).", std::to_string(r.status)) + (why.empty() ? "" : " " + why);
				}
			}

			Tiles tiles;
			std::string problem;
			bool busy = false, sent = false;	// sent: a game that turns up now is the one asked for
			std::set<std::string> before;
			int level = 0;	// what was asked for
			bool timed = false;
			int shownLeft = 0;
		};
	}
	std::unique_ptr<Screen> aiScreen(App& a, bool start) { return std::make_unique<Ai>(a, start); }
}
