// Which puzzles: today's, or one after another, of a kind and as hard as one likes. What was chosen last is there again.
#include "app.h"
#include "lang.h"
#include "theme.h"
#include "ui/tiles.h"
#include <algorithm>

namespace app
{
	extern const PuzzleKind PUZZLE_THEMES[PUZZLE_THEME_COUNT] = {{"mix", N_("All kinds")}, {"mateIn1", N_("Mate in 1")}, {"mateIn2", N_("Mate in 2")}, {"mateIn3", N_("Mate in 3")},
		{"fork", N_("Fork")}, {"pin", N_("Pin")}, {"skewer", N_("Skewer")}, {"discoveredAttack", N_("Discovered attack")},
		{"sacrifice", N_("Sacrifice")}, {"opening", N_("Opening")}, {"middlegame", N_("Middlegame")}, {"endgame", N_("Endgame")}};
	extern const PuzzleKind PUZZLE_LEVELS[PUZZLE_LEVEL_COUNT] = {{"easiest", N_("Very easy")}, {"easier", N_("Easy")}, {"normal", N_("Normal")}, {"harder", N_("Hard")}, {"hardest", N_("Very hard")}};

	namespace
	{
		constexpr int START = PUZZLE_LEVEL_COUNT + PUZZLE_THEME_COUNT + 1;	// its tile, after the choices and today's

		class Puzzles : public Screen
		{
		public:
			explicit Puzzles(App& a) : Screen(a) { fill(); tiles.chosen = START; }
			bool events() const override { return true; }
			bool welcomes() const override { return true; }
			void press(Button b) override
			{
				if (b == Button::B) app.go(homeScreen(app));
				else tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void drawTop(Panel& p) override
			{
				const auto& set = app.store.set;
				drawHead(p, tr("Puzzles"), app.online() ? "" : tr("No Wi-Fi"));
				drawCard(p, 16, 72, 608, 186);
				p.disc(118, 165, 74, tint::ROSE);
				p.icon(Icon::Puzzle, 70, 117, 96, tint::INK);
				p.label(216, 98, tr(PUZZLE_THEMES[set.puzzleTheme].name), 36, 392, theme.ink, true);
				for (int i = 0; i < PUZZLE_LEVEL_COUNT; i++) p.round(218 + i * 64, 166, 56, 9, 4, i <= set.puzzleLevel ? theme.accent : fade(theme.ink, 40));
				p.label(216, 190, tr(PUZZLE_LEVELS[set.puzzleLevel].name), 20, 392, theme.ink, true);
				int y = 280;
				auto say = [&](const std::string& s, SDL_Color c, Icon i) {
					p.icon(i, 28, y, 26, c);
					for (auto& l : p.wrap(s, 18, 540, 3)) { p.label(68, y, l, 18, 544, c); y += 27; }
					y += 12;
				};
				say(tr("Find the best moves in positions from real games on Lichess."), theme.ink, Icon::Board);
				say(tr("You need no account for it, and your puzzle rating on Lichess stays as it is."), theme.dim, Icon::Info);
			}
			void drawBottom(Panel& p) override
			{
				drawHead(p, tr("Puzzles"), tr("B  Back"));
				p.label(20, 58, tr("How hard"), 15, 300, theme.dim);
				p.label(20, 146, tr("What kind"), 15, 300, theme.dim);
				tiles.draw(p);
			}

		private:
			void fill()
			{
				const int chosen = tiles.chosen;
				auto& s = app.store.set;
				std::vector<Tile> all;
				auto set = [this](int& what, int to) { return [this, &what, to] { if (what != to) { what = to; app.store.save(); } fill(); app.refresh(); }; };
				for (int i = 0; i < PUZZLE_LEVEL_COUNT; i++) all.push_back({{16 + i * 123, 80, 116, 58}, tr(PUZZLE_LEVELS[i].name), "", set(s.puzzleLevel, i), 17, s.puzzleLevel == i});
				for (int i = 0; i < PUZZLE_THEME_COUNT; i++) all.push_back({{16 + i % 4 * 154, 168 + i / 4 * 66, 146, 58}, tr(PUZZLE_THEMES[i].name), "", set(s.puzzleTheme, i), 17, s.puzzleTheme == i});
				all.push_back({{16, 378, 300, 88}, tr("Today's puzzle"), "", [this] { app.go(puzzleScreen(app, true)); }, 20});
				all.back().with(Icon::Star);
				all.push_back({{324, 378, 300, 88}, tr("Begin"), "", [this] { app.go(puzzleScreen(app, false)); }, 24});
				all.back().with(Icon::Play).first();
				tiles.all = std::move(all);
				tiles.chosen = chosen;
			}
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> puzzlesScreen(App& a) { return std::make_unique<Puzzles>(a); }
}
