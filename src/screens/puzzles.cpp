// Which puzzles: today's, or one after another, of a kind and as hard as one likes. What was chosen last is there again.
#include "app.h"
#include "lang.h"
#include "theme.h"
#include "ui/tiles.h"
#include <algorithm>

namespace app
{
	extern const PuzzleKind PUZZLE_THEMES[PUZZLE_THEME_COUNT] = {
		{"mix", N_("All kinds"), N_("Every kind, so you have to find out yourself what there is. As in a real game.")},
		{"mateIn1", N_("Mate in 1"), N_("Checkmate with a single move.")},
		{"mateIn2", N_("Mate in 2"), N_("Checkmate with your second move, whatever the answer is.")},
		{"mateIn3", N_("Mate in 3"), N_("Checkmate with your third move, whatever the answers are.")},
		{"fork", N_("Fork"), N_("One piece attacks two or more at the same time.")},
		{"pin", N_("Pin"), N_("One piece can't move, or a more valuable one behind it is lost.")},
		{"skewer", N_("Skewer"), N_("The more valuable piece is attacked. When it moves away, the one behind it is taken.")},
		{"discoveredAttack", N_("Discovered attack"), N_("One piece moves out of the way, and the one behind it attacks.")},
		{"sacrifice", N_("Sacrifice"), N_("Giving up a piece or pawn to get more for it in the end.")},
		{"opening", N_("Opening"), N_("Chances in the first moves of a game.")},
		{"middlegame", N_("Middlegame"), N_("Chances in the middle of a game, with many pieces left.")},
		{"endgame", N_("Endgame"), N_("Chances at the end of a game, with few pieces left.")}};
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
			void tick(int64_t) override { if (state() != drawn) { fill(); app.refresh(); } }	// (the account may have come or gone)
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
				say(tr(PUZZLE_THEMES[set.puzzleTheme].about), theme.ink, Icon::Eye);
				const Account& who = app.accounts.now();
				if (!who) say(tr("You need no account for it. With one, puzzles count for your puzzle rating on Lichess."), theme.dim, Icon::Info);
				else if (!who.puzzles) say(tr("For your puzzle rating on Lichess to count, sign in again once. The sign-in so far only allows games."), theme.warn, Icon::Info);
				else
				{
					say(tr("Your puzzle rating: {1}", puzzleRatingText(app.accounts.ratings())), theme.ink, Icon::User);
					say(set.rated ? tr("It goes up when you solve one at the first try, and down after a wrong move. With a hint a puzzle doesn't count.") : tr("It stays as it is: puzzles don't count now."), theme.dim, Icon::Info);
				}
			}
			void drawBottom(Panel& p) override
			{
				drawHead(p, tr("Puzzles"), tr("B  Back"));
				p.label(20, 53, tr("How hard"), 15, 300, theme.dim);
				p.label(20, 142, tr("What kind"), 15, 300, theme.dim);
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
				all.push_back({{16, 378, 212, 88}, tr("Today's puzzle"), "", [this] { app.go(puzzleScreen(app, true)); }, 18});
				all.back().with(Icon::Star);
				all.push_back({{424, 378, 200, 88}, tr("Begin"), "", [this] { app.go(puzzleScreen(app, false)); }, 24});
				all.back().with(Icon::Play).first();
				drawn = state();
				if (drawn == 2)
				{
					all.push_back({{236, 378, 180, 88}, tr("For the rating"), "", [this] { auto& s = app.store.set; s.rated = !s.rated; app.store.save(); fill(); app.refresh(); }, 18});
					all.back().toggle = s.rated;
				}
				else all.push_back({{236, 378, 180, 88}, drawn ? tr("Sign in again") : tr("Sign in to Lichess"), "", [this] { if (!app.accounts.busy()) app.go(loginScreen(app)); }, 18});
				tiles.all = std::move(all);
				tiles.chosen = chosen;
			}
			int state() const { return !app.accounts.now() ? 0 : app.accounts.now().puzzles ? 2 : 1; }
			int drawn = -1;
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> puzzlesScreen(App& a) { return std::make_unique<Puzzles>(a); }
}
