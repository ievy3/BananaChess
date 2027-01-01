// Puzzles of Lichess's, today's or one after another: the best moves are to be found on the bottom panel's board; about it, and the game it's from, on the
// top one. Needs no account; with one, what becomes of them counts for its puzzle rating.
#include "app.h"
#include "applog.h"
#include "chess/puzzle.h"
#include "clock.h"
#include "lang.h"
#include "theme.h"
#include "ui/board_view.h"
#include "ui/game_look.h"
#include "ui/tiles.h"
#include <algorithm>
#include <deque>
#include <set>

namespace app
{
	namespace
	{
		class PuzzlePage : public Screen
		{
		public:
			PuzzlePage(App& a, bool today) : Screen(a), today(today) { load(); }

			void press(Button b) override
			{
				if (!puzzle)
				{
					if (b == Button::B) app.go(puzzlesScreen(app));
					else if (b == Button::A && !problem.empty()) load();
					return;
				}
				if (b == Button::L || b == Button::R) browse(b == Button::L ? -1 : 1);
				else if (b == Button::X) flip();
				else if ((b == Button::A || b == Button::B) && back()) browse(MOST);
				else if (b == Button::A && puzzle->solved()) { if (bootMs() >= changedAt + GUARD) next(); }
				else if (b == Button::Y) { if (bootMs() >= changedAt + GUARD) help(); }
				else if (board.press(b)) played();
				else if (b == Button::B) app.go(puzzlesScreen(app));
			}

			bool pointer(Pointer::Kind k, int x, int y) override
			{
				// (a finger that comes down as the buttons change doesn't press the new ones)
				if (k == Pointer::Down) deaf = x >= BoardInput::SIZE && bootMs() < changedAt + GUARD;
				if (deaf) return false;
				const bool a = band.pointer(k, x, y);
				band.chosen = -1;	// (the d-pad is the board's)
				if (!puzzle) return a;
				const bool b = board.pointer(k, x, y);
				played();
				return a || b;
			}

			void lid(bool closed) override { if (closed) board.cancel(); }
			void reconnect(bool) override { if (!puzzle || loading) load(); }	// (what was asked for is never answered now)
			void tick(int64_t now) override
			{
				if (due != Due::None && now >= dueAt) proceed();
				if (loading && !puzzle) if (const int left = restS(now); left != shownLeft) { shownLeft = left; app.refresh(); }
			}
			int waitMs(int64_t now) const override { return due == Due::None ? 1000 : (int)std::clamp<int64_t>(dueAt - now, 0, 1000); }

			void drawTop(Panel& p) override;
			void drawBottom(Panel& p) override
			{
				if (puzzle)
				{
					const Moment& m = shown().at(ply);
					const auto what = slide.see(m.board, m.last, board.dropped());
					if (what != Slide::Nothing) app.sound(what == Slide::Taken ? Sounds::Take : Sounds::Piece);
					drawPlay(p, app.bottomPieces, m, board, &slide);
					// (not before the piece is there)
					if (const int to = m.last.to; judged() && to >= 0 && slide.at() >= 1) drawBadge(p, board.column(to) * BoardInput::CELL, board.row(to) * BoardInput::CELL, due != Due::Back);
				}
				else drawPlay(p, app.bottomPieces, Moment(), board);
				band.draw(p);
				if (!puzzle)
				{
					text(p, 240, problem.empty() ? getting() : problem, problem.empty() ? theme.dim : theme.warn, 6);
					return;
				}
				for (bool above : {true, false})
				{
					Side s;
					s.white = above == board.blackBelow();
					s.turn = !puzzle->solved() && shown().whiteToMove() == s.white;
					s.name = s.white ? tr("White") : tr("Black");
					drawSeat(p, app.bottomPieces, above ? 4 : 404, s);
				}
				text(p, 280, says(), puzzle->solved() && !given ? theme.accent : due == Due::Back ? theme.warn : theme.ink, 3);
			}

		private:
			static constexpr int GUARD = 400, MOST = 1 << 20;
			// what happens by itself: the other side's move that gives the chance, its answers, a wrong move taken back,
			// the solution move by move
			enum class Due { None, Opening, Answer, Back, Show };
			static constexpr int AT_ONCE = 5;	// puzzles asked for; the next ones while there's still one left

			const Position& shown() const { return due == Due::Back ? tried : puzzle->position(); }
			bool back() const { return due == Due::None && ply < shown().plies(); }	// an earlier position is shown

			// the move just made by the player is what's shown
			bool judged() const { return due == Due::Back || due == Due::Answer || (puzzle->solved() && !given && !back()); }

			void load()
			{
				const int mine_ = ++asked;
				const auto& set = app.store.set;
				loading = app.online();
				problem = loading ? "" : tr("No Wi-Fi");
				shownLeft = restS(bootMs());
				// (asked for with the account they're as hard as its rating says, and new to it)
				const bool known = !today && !anyone && app.accounts.now().puzzles;
				const std::string path = today ? "/api/puzzle/daily" : std::string("/api/puzzle/batch/") + PUZZLE_THEMES[set.puzzleTheme].key + "?nb=" + std::to_string(AT_ONCE) + "&difficulty=" + PUZZLE_LEVELS[set.puzzleLevel].key;
				auto then = mine([this, mine_, known, token = app.accounts.now().token](const HttpResult& r) {
					if (mine_ != asked) return;
					if (known && (r.status == 401 || r.status == 403))
					{
						// (they're to be had without it too)
						logf("puzzle: not with the account: %ld", r.status);
						// (another account signed in meanwhile: asked for with that one)
						anyone = token == app.accounts.now().token;
						if (r.status == 403) app.accounts.noPuzzles(token);
						load();
						return;
					}
					if (const auto g = known && r.ok() ? readGlicko(r.body) : std::nullopt) app.accounts.puzzleRating(token, g->rating, g->guess);
					answer(r);
				});
				if (loading && known) app.lichess("GET", path, "", std::move(then));
				else if (loading) app.fetch(path, std::move(then));
				if (!puzzle) follow();
			}

			void answer(const HttpResult& r)
			{
				loading = false;
				if (r.ok())
				{
					if (!today) for (auto& p : Puzzle::readAll(r.body)) { if (seen.insert(p.id).second) waiting.push_back(std::move(p)); else again_.push_back(std::move(p)); }
					else if (auto p = Puzzle::read(r.body)) waiting.push_back(std::move(*p));
					// (few of a kind: one that has been solved is better than none)
					if (waiting.empty() && !puzzle) waiting.swap(again_);
					again_.clear();
					if (puzzle) return;
					if (!waiting.empty()) { begin(); return; }
					logf("puzzle: can't be read, %zu bytes", r.body.size());
					problem = tr("This puzzle can't be shown.");
				}
				else
				{
					logf("puzzle: %ld %s", r.status, r.error.c_str());
					problem = r.status == 429 ? tr("Lichess asks for a pause: {1} s", "60") : r.status ? tr("Lichess refused ({1}).", std::to_string(r.status))
						: r.certificate ? tr("The handheld's clock isn't set yet. Try again in a moment.") : tr("Lichess can't be reached. Check the Wi-Fi.");
				}
				if (!puzzle) follow();
			}

			void begin()
			{
				puzzle = std::move(waiting.front());
				waiting.pop_front();
				logf("puzzle: %s, %d", puzzle->id.c_str(), puzzle->rating);
				counted = told = toldRated = false;
				open();
				if (!today && waiting.size() < 2 && !loading) load();
			}
			void next()
			{
				today = false;
				board.cancel();
				if (!waiting.empty()) { begin(); return; }
				puzzle.reset();
				due = Due::None;
				if (loading) follow();
				else load();
			}

			// it begins with the move before, so that one sees what the other side has done
			void open()
			{
				ply = puzzle->start() - 1;
				slide = {};
				flipped = hinted = given = helped = false;
				later(Due::Opening, 900);
				follow();
			}
			void again() { puzzle->again(); open(); helped = true; }	// (it's known by now)

			void later(Due d, int ms) { due = d; dueAt = bootMs() + ms; }
			void proceed()
			{
				const Due was = due;
				due = Due::None;
				if (was == Due::Answer) { puzzle->answer(); hinted = false; }
				if (was == Due::Show) { puzzle->show(); if (!puzzle->solved()) later(Due::Show, 900); else { logf("puzzle: solution shown"); count(false); } }
				ply = shown().plies();
				follow();
			}

			// first which piece it is, then how it goes on
			void help()
			{
				if (puzzle->solved() || due == Due::Show) return;
				if (due != Due::None) proceed();
				if (puzzle->solved()) return;
				ply = shown().plies();
				helped = true;
				if (hinted) { given = true; tell(false); board.cancel(); later(Due::Show, 100); follow(); return; }
				hinted = true;
				follow();
				board.point(puzzle->piece());
			}
			// Lichess is told once of each, as its own page does it: at the first wrong move, or when it's solved. With a hint it doesn't count
			void tell(bool win)
			{
				const Account& who = app.accounts.now();
				if (told || !who.puzzles) return;
				const bool rated = app.store.set.rated && !helped;
				if (!app.solves.add(who.id, {puzzle->id, today ? PUZZLE_THEMES[0].key : PUZZLE_THEMES[app.store.set.puzzleTheme].key, win, rated})) return;
				told = true;
				toldRated = rated;
			}
			void count(bool alone) { if (!counted) { counted = true; all++; own += alone; } }

			// a move made on the board
			void played()
			{
				const std::string m = board.take();
				if (m.empty() || due != Due::None) return;
				tried = puzzle->position();
				tried.play(m);
				switch (puzzle->play(m))
				{
				case Puzzle::Wrong: tell(false); later(Due::Back, 900); app.sound(Sounds::Wrong); break;
				case Puzzle::Right: later(Due::Answer, 600); app.sound(Sounds::Right); break;
				case Puzzle::Solved: logf("puzzle: solved, %d wrong", puzzle->wrong); if (!puzzle->wrong) tell(true); count(!puzzle->wrong && !helped); app.sound(Sounds::Solved); break;
				}
				ply = shown().plies();
				follow();
			}

			void flip() { flipped = !flipped; follow(); }

			void browse(int by)
			{
				while (due != Due::None) proceed();	// (what was about to happen has happened)
				const size_t to = (size_t)std::clamp<int64_t>((int64_t)ply + by, 0, (int64_t)shown().plies());
				if (to == ply) return;
				ply = to;
				board.cancel();
				follow();
			}

			// after anything has changed: the board, the buttons and both panels
			void follow()
			{
				if (puzzle)
				{
					board.turn(puzzle->white == flipped);
					board.show(puzzle->position(), due == Due::None && !puzzle->solved() && !back());
				}
				else board.cancel();
				const int kind = !puzzle ? problem.empty() ? 0 : 1 : back() ? 2 : puzzle->solved() ? 3 : due == Due::Show ? 4 : hinted ? 5 : 6;
				app.refresh();
				if (kind == buttons) return;	// (the same ones stay, with a finger that's on one of them)
				buttons = kind;
				changedAt = bootMs();
				band = {};
				band.chosen = -1;
				auto add = [&](int x, int y, int w, const std::string& s, Icon i, std::function<void()> f, bool main = false) {
					band.all.push_back({{x, y, w, 72}, s, "", std::move(f), 17});
					Tile& t = band.all.back();
					t.small = true;
					t.icon = i;
					t.main = main;
				};
				if (puzzle)
				{
					add(486, 84, 71, "", Icon::Left, [this] { browse(-1); });
					add(563, 84, 71, "", Icon::Right, [this] { browse(1); });
					add(486, 164, 71, tr("Flip"), Icon::Flip, [this] { flip(); });
				}
				add(puzzle ? 563 : 486, puzzle ? 164 : 84, puzzle ? 71 : 148, tr("Home"), Icon::Home, [this] { app.go(homeScreen(app)); });
				if (kind == 1) add(486, 324, 148, tr("Try again"), Icon::Again, [this] { load(); }, true);
				if (kind == 2) add(486, 324, 148, tr("To the present"), Icon::Again, [this] { browse(MOST); }, true);
				if (kind == 3) add(486, 324, 71, tr("Once more"), Icon::Again, [this] { again(); });
				if (kind == 3) add(563, 324, 71, tr("Next"), Icon::Play, [this] { next(); }, true);
				if (kind == 5) add(486, 324, 148, tr("Show the solution"), Icon::Eye, [this] { help(); });
				if (kind == 6) add(486, 324, 148, tr("Hint"), Icon::Ask, [this] { help(); });
			}

			std::string title() const { return today ? tr("Today's puzzle") : tr(PUZZLE_THEMES[app.store.set.puzzleTheme].name); }
			static int restS(int64_t now) { const int64_t t = restUntil(); return t > now ? (int)((t - now + 999) / 1000) : 0; }
			std::string getting() const { return shownLeft ? tr("Lichess asks for a pause: {1} s", std::to_string(shownLeft)) : tr("Getting the puzzle"); }
			std::string says() const
			{
				if (due == Due::Back) return tr("Not that one");
				if (given) return tr("The solution");
				if (puzzle->solved()) return tr("Solved!");
				if (due == Due::Answer) return tr("Right!");
				if (hinted) return tr("Move the piece on {1}", squareName(puzzle->piece()));
				if (puzzle->position().plies() > puzzle->start() && due == Due::None) return tr("Right! What next?");
				return puzzle->white ? tr("Find the best move for White") : tr("Find the best move for Black");
			}
			static std::string squareName(int s) { return {(char)('a' + s % 8), (char)('1' + s / 8)}; }
			void text(Panel& p, int middle, const std::string& s, SDL_Color c, int most)
			{
				const auto lines = p.wrap(s, 17, 144, most, true);
				int y = middle - (int)lines.size() * 12;
				for (auto& l : lines) { p.label(486, y, l, 17, 148, c, true, 0); y += 24; }
			}

			bool today;
			std::optional<Puzzle> puzzle;
			std::deque<Puzzle> waiting, again_;	// the next ones; and those that were there before
			std::set<std::string> seen;
			int own = 0, all = 0;	// solved without a wrong move or help, of how many
			bool anyone = false;	// Lichess doesn't give them to this account
			bool told = false, toldRated = false;	// Lichess of this one; and it counts there
			bool counted = false, hinted = false, given = false, helped = false;	// of this one: it's in those; which piece it is was told for this move; the solution was shown; either
			Position tried;	// with a wrong move
			Slide slide;
			BoardInput board;
			Tiles band;	// beside the board
			size_t ply = 0;	// what's shown: after so many moves
			Due due = Due::None;
			int64_t dueAt = 0, changedAt = -GUARD;	// changedAt: when other buttons came up
			int asked = 0, buttons = -1, shownLeft = 0;
			std::string problem;
			bool loading = false, flipped = false, deaf = false;
		};

		void PuzzlePage::drawTop(Panel& p)
		{
			if (!puzzle)
			{
				drawHead(p, title(), app.online() ? "" : tr("No Wi-Fi"));
				p.icon(Icon::Puzzle, 272, 170, 96, theme.faint);
				int y = 290;
				for (auto& l : p.wrap(problem.empty() ? getting() : problem, 19, 560, 3)) { p.label(40, y, l, 19, 560, problem.empty() ? theme.dim : theme.warn, false, 0); y += 28; }
				return;
			}
			const Position& g = shown();
			const Placement& b = g.at(ply).board;
			for (bool above : {true, false})
			{
				Side s;
				s.white = above == board.blackBelow();
				s.turn = !puzzle->solved() && g.whiteToMove() == s.white;
				s.name = s.white ? tr("White") : tr("Black");
				s.say = s.turn && s.white == puzzle->white && due == Due::None ? tr("Your move") : "";
				s.taken = takenBy(s.white, b);
				s.ahead = s.white ? g.at(ply).material : -g.at(ply).material;
				drawBand(p, app.topPieces, above ? 0 : 404, s);
			}
			drawMoves(p, g.san(), ply);
			int y = 94;
			// (what matters most comes first: the rest is left out where there's no room above the buttons' names)
			auto say = [&](const std::string& s, int size, SDL_Color c, bool bold) {
				if (y + (int)p.wrap(s, size, 202, 5, bold).size() * (size * 3 / 2) <= 308) app::say(p, y, s, size, c, bold);
			};
			say(title(), 20, theme.accent, true);
			say(tr("Rating {1}", std::to_string(puzzle->rating)), 17, theme.ink, true);
			const Account& who = app.accounts.now();
			if (who.puzzles)
			{
				const auto by = toldRated ? app.solves.change(puzzle->id) : std::nullopt;
				const std::string now = puzzleRatingText(app.accounts.ratings());
				if (by) say(tr("Your rating: {1}", now + (*by < 0 ? " (\u2212" : " (+") + std::to_string(std::abs(*by)) + ")"), 17, *by < 0 ? theme.warn : theme.accent, true);
				else say(tr("Your rating: {1}", now), 17, theme.ink, true);
				if (app.store.set.rated && helped && !toldRated) say(tr("With a hint it doesn't count"), 17, theme.dim, false);
				else if (told && app.solves.waiting(puzzle->id) && !app.online()) say(tr("Lichess will be told when there's Wi-Fi"), 17, theme.dim, false);
			}
			else if (puzzle->plays) say(tr("Played {1} times", std::to_string(puzzle->plays)), 17, theme.dim, false);
			if (back()) say(tr("Half-move {1} of {2}", std::to_string(ply), std::to_string(g.plies())), 17, theme.warn, true);
			if (puzzle->solved() && !puzzle->wrong && !helped) say(tr("Solved at the first try"), 17, theme.accent, true);
			else if (puzzle->wrong) say(tr("Wrong tries: {1}", std::to_string(puzzle->wrong)), 17, theme.ink, false);
			if (all) say(tr("Solved alone: {1} of {2}", std::to_string(own), std::to_string(all)), 17, theme.ink, false);
			drawHint(p, 418, 309, tr("Y  Hint"), 15, 202);
			drawHint(p, 418, 338, tr("L/R  Look back"), 15, 202);
			drawHint(p, 418, 367, tr("B  Back"), 15, 202);
		}
	}
	std::unique_ptr<Screen> puzzleScreen(App& a, bool today) { return std::make_unique<PuzzlePage>(a, today); }
}
