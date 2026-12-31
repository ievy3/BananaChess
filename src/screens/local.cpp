// Two people at one handheld: the board on the bottom panel, the moves on the top one. No network.
#include "app.h"
#include "clock.h"
#include "game/local.h"
#include "lang.h"
#include "theme.h"
#include "ui/board_view.h"
#include "ui/game_look.h"
#include "ui/tiles.h"
#include <algorithm>

namespace app
{
	namespace
	{
		using End = LocalGame::End;

		class Local : public Screen
		{
		public:
			explicit Local(App& a) : Screen(a), game(a.store.folder()) { follow(); }
			~Local() override { if (game.unsaved()) game.save(); }

			void press(Button b) override
			{
				if (menu)
				{
					if (b == Button::B || b == Button::Start) open(false);
					else page.press(b);
					return;
				}
				if (ask != Ask::None)
				{
					// (a press meant for what was there just before doesn't answer it)
					if ((b == Button::A || b == Button::B) && bootMs() >= askedAt + GUARD) { answer(b == Button::A); return; }
					if (b != Button::L && b != Button::R) return;
					answer(false);
				}
				if (b == Button::L || b == Button::R) browse(b == Button::L ? -1 : 1);
				else if (b == Button::Start) open(true);
				else if (b == Button::X) flip();
				else if (b == Button::Y) { if (game.end() == End::None) offerDraw(); }
				else if (b == Button::B && back()) browse(1 << 20);
				else if (b == Button::A && back()) browse(1 << 20);
				else { board.press(b); played(); }
			}

			bool pointer(Pointer::Kind k, int x, int y) override
			{
				// a finger that came down before the buttons changed, or right after, doesn't press the new ones: they're made anew
				// for the one, and for the other
				if (k == Pointer::Down) deaf = (menu || x >= BoardInput::SIZE) && bootMs() < askedAt + GUARD;
				if (deaf) return false;
				if (menu) return page.pointer(k, x, y);
				const bool a = band.pointer(k, x, y);
				band.chosen = -1;	// (the d-pad is the board's)
				if (menu) return true;
				const bool b = board.pointer(k, x, y);
				played();
				return a || b;
			}

			void lid(bool closed) override { if (closed) { board.cancel(); keep(); } }
			// (after the move has been drawn, to its end: a card can take its time)
			void tick(int64_t) override { if (game.unsaved() && !app.bottom.dirty && !app.bottom.again) keep(); }
			int waitMs(int64_t) const override { return game.unsaved() && !app.bottom.again ? 0 : 1000; }

			void drawTop(Panel& p) override;
			void drawBottom(Panel& p) override
			{
				if (menu) { drawHead(p, tr("Two players"), tr("B  Back")); page.draw(p); return; }
				sees(app.bottomPieces, p);
				band.draw(p);
				for (bool above : {true, false})
				{
					const bool white = above == board.blackBelow();
					const int y = above ? 4 : 404;
					const bool turn = game.end() == End::None && game.position().whiteToMove() == white;
					Side s;
					s.white = white;
					s.turn = turn;
					s.name = white ? tr("White") : tr("Black");
					drawSeat(p, app.bottomPieces, y, s);
				}
				if (ask != Ask::None)
				{
					const auto lines = p.wrap(question(), 17, 144, 3, true);
					int y = 280 - (int)lines.size() * 12;
					for (auto& l : lines) { p.label(486, y, l, 17, 148, theme.ink, true, 0); y += 24; }
				}
				else if (!back())
				{
					const auto lines = p.wrap(game.end() != End::None ? result() : shown().whiteToMove() ? tr("White to move") : tr("Black to move"), 17, 144, 2, true);
					int y = 360 - (int)lines.size() * 12;
					for (auto& l : lines) { p.label(486, y, l, 17, 148, game.end() != End::None ? theme.accent : theme.ink, true, 0); y += 24; }
				}
			}

		private:
			void sees(const Pieces& pieces, Panel& p)
			{
				const Moment& m = shown().at(ply);
				const auto what = slide.see(m.board, m.last, board.dropped());
				if (what != Slide::Nothing) app.sound(what == Slide::Taken ? Sounds::Take : Sounds::Piece);
				drawPlay(p, pieces, m, board, &slide);
			}

			static constexpr int GUARD = 400;
			enum class Ask { None, Move, Draw, Resign, Fresh };

			// what's shown: the game, or the game with the move that's being asked about
			bool ended = false;
			const Position& shown() const { return ask == Ask::Move ? tried : game.position(); }
			bool back() const { return ply < shown().plies(); }	// an earlier position is shown

			// after anything has changed: the board, the buttons and both panels
			void follow(bool stay = false)
			{
				if (!stay) ply = shown().plies();
				if (const bool now = game.end() != End::None; now != ended && (ended = now)) app.sound(Sounds::End);
				board.turn((app.store.set.turns && !game.position().whiteToMove()) != flipped);
				board.show(game.position(), game.end() == End::None && ask == Ask::None && !back());
				buttons();
				app.refresh();
			}

			void buttons()
			{
				band = {};
				band.chosen = -1;
				const bool over = game.end() != End::None;
				auto add = [&](int x, int y, int w, const std::string& s, Icon i, std::function<void()> f, bool main = false) {
					band.all.push_back({{x, y, w, 72}, s, "", std::move(f), 17});
					Tile& t = band.all.back();
					t.small = true;
					t.icon = i;
					t.main = main;
				};
				add(486, 84, 71, "", Icon::Left, [this] { browse(-1); });
				add(563, 84, 71, "", Icon::Right, [this] { browse(1); });
				add(486, 164, 71, tr("Flip"), Icon::Flip, [this] { flip(); });
				add(563, 164, 71, tr("Menu"), Icon::Menu, [this] { open(true); });
				if (ask != Ask::None)
				{
					add(486, 324, 71, tr("No"), Icon::Close, [this] { answer(false); });
					add(563, 324, 71, tr("Yes"), Icon::Check, [this] { answer(true); }, true);
					return;
				}
				if (over)
				{
					add(486, 244, 71, tr("Home"), Icon::Home, [this] { app.go(homeScreen(app)); });
					add(563, 244, 71, tr("New"), Icon::Plus, [this] { fresh(); }, true);
				}
				else
				{
					if (game.position().canClaimDraw()) add(486, 244, 71, tr("Draw"), Icon::Draw, [this] { offerDraw(); });
					add(563, 244, 71, tr("Resign"), Icon::Flag, [this] { put(Ask::Resign); });
				}
				if (back()) add(486, 324, 148, tr("To the present"), Icon::Again, [this] { browse(1 << 20); }, true);
			}

			void put(Ask a)
			{
				ask = a;
				askedAt = bootMs();
				board.cancel();
				follow();
			}

			void answer(bool yes)
			{
				const Ask was = ask;
				ask = Ask::None;
				askedAt = bootMs();
				if (yes && was == Ask::Move) game.play(move);
				else if (yes && was == Ask::Draw) game.draw();
				else if (yes && was == Ask::Resign) game.resign();
				else if (yes && was == Ask::Fresh) game.fresh();
				follow();
			}

			// a move made on the board
			void played()
			{
				const std::string m = board.take();
				if (m.empty()) return;
				if (app.store.set.confirm)
				{
					move = m;
					tried = game.position();
					tried.play(m);
					put(Ask::Move);
					return;
				}
				game.play(m);
				follow();
			}

			void offerDraw()
			{
				if (game.position().canClaimDraw()) put(Ask::Draw);
				else app.toast(tr("One can draw once a position is there for the third time, or after 50 moves each without a capture or a pawn's move."), 6000);
			}

			void fresh()
			{
				if (game.end() == End::None && game.position().plies()) { put(Ask::Fresh); return; }
				game.fresh();
				askedAt = bootMs();
				follow();
			}

			void flip() { flipped = !flipped; follow(true); }

			void browse(int by)
			{
				if (ask != Ask::None) answer(false);
				const int to = (int)std::clamp<int64_t>((int64_t)ply + by, 0, (int64_t)shown().plies());
				if (to == (int)ply) return;
				ply = to;
				board.cancel();
				follow(true);
			}

			void keep()
			{
				if (!game.unsaved() || game.save() || warned) return;
				warned = true;
				app.toast(tr("The game can't be saved on the card."), 5000);
			}

			void open(bool on)
			{
				menu = on;
				askedAt = bootMs();
				if (ask != Ask::None) ask = Ask::None;
				board.cancel();
				follow();
				if (!on) return;
				const bool going = game.end() == End::None;
				page = {};
				auto add = [&](Icon icon, const std::string& s, const std::string& sub, std::function<void()> f, bool off = false, int toggle = -1) {
					const int i = (int)page.all.size();
					page.all.push_back({{16 + i % 2 * 308, 72 + i / 2 * 100, 300, 92}, s, sub, std::move(f), 19, false, off});
					page.all.back().icon = icon;
					page.all.back().toggle = toggle;
				};
				add(Icon::Board, tr("Back to the board"), "", [this] { open(false); });
				add(Icon::Undo, tr("Take back the last move"), "", [this] { if (game.takeBack()) open(false); }, !going || !game.position().plies());
				add(Icon::Draw, tr("End as a draw"), "", [this] { if (game.end() != End::None) return; if (game.position().canClaimDraw()) open(false); offerDraw(); }, !going || !game.position().canClaimDraw());
				add(Icon::Flag, tr("Resign"), going ? (game.position().whiteToMove() ? tr("White to move") : tr("Black to move")) : "", [this] { if (game.end() == End::None) { open(false); put(Ask::Resign); } }, !going);
				add(Icon::Flip, tr("Turn it each move"), "", [this] { app.store.set.turns = !app.store.set.turns; app.store.save(); redo(); }, false, app.store.set.turns);
				add(Icon::Ask, tr("Ask before each move"), "", [this] { app.store.set.confirm = !app.store.set.confirm; app.store.save(); redo(); }, false, app.store.set.confirm);
				add(Icon::Plus, tr("New game"), "", [this] { open(false); fresh(); });
				add(Icon::Exit, tr("Leave"), going && game.position().plies() ? tr("The game is kept") : "", [this] { app.go(homeScreen(app)); });
			}
			void redo() { const int at = page.chosen; open(true); page.chosen = at; askedAt = -GUARD; }

			std::string question() const
			{
				const bool white = game.position().whiteToMove();
				if (ask == Ask::Move) return tr("{1}?", tried.san().back());
				if (ask == Ask::Draw) return tr("End as a draw?");
				if (ask == Ask::Resign) return white ? tr("White resigns?") : tr("Black resigns?");
				return tr("Drop this game?");
			}
			std::string result() const { return game.winner() == 'w' ? tr("White has won") : game.winner() == 'b' ? tr("Black has won") : tr("Drawn"); }
			std::string reason() const
			{
				switch (game.end())
				{
				case End::Checkmate: return tr("Checkmate");
				case End::Stalemate: return tr("Stalemate: no move is left, and the king isn't in check");
				case End::Material: return tr("Neither side has enough pieces to win");
				case End::Moves75: return tr("75 moves each without a capture or a pawn's move");
				case End::Agreed: return tr("Ended as a draw");
				case End::Resigned: return game.winner() == 'w' ? tr("Black resigned") : tr("White resigned");
				case End::None: break;
				}
				return "";
			}

			LocalGame game;
			Slide slide;
			BoardInput board;
			Tiles band, page;	// beside the board; the menu's
			Position tried;	// with the move asked about
			std::string move;
			size_t ply = 0;	// what's shown: after so many moves
			Ask ask = Ask::None;
			int64_t askedAt = -GUARD;	// when the buttons beside the board last changed
			bool menu = false, flipped = false, deaf = false, warned = false;
		};

		void Local::drawTop(Panel& p)
		{
			const Position& g = shown();
			const bool over = game.end() != End::None;
			for (bool above : {true, false})
			{
				const bool white = above == board.blackBelow(), turn = !over && game.position().whiteToMove() == white;
				Side s;
				s.white = white;
				s.turn = turn;
				s.won = over && game.winner() == (white ? 'w' : 'b');
				s.name = white ? tr("White") : tr("Black");
				s.say = s.won ? tr("Won") : turn ? (game.position().now().check >= 0 ? tr("In check") : tr("To move")) : "";
				s.taken = takenBy(white, g.at(ply).board);
				s.ahead = white ? g.at(ply).material : -g.at(ply).material;
				drawBand(p, app.topPieces, above ? 0 : 404, s);
			}
			drawMoves(p, g.san(), ply);

			int y = 94;
			auto say = [&](const std::string& s, int size, SDL_Color c, bool bold) { app::say(p, y, s, size, c, bold); };
			if (over) { say(result(), 24, theme.accent, true); say(reason(), 17, theme.ink, false); }
			if (back()) say(tr("Half-move {1} of {2}", std::to_string(ply), std::to_string(g.plies())), 17, theme.warn, true);
			const int m = g.at(ply).material;
			say(m > 0 ? tr("White is ahead by {1}", std::to_string(m)) : m < 0 ? tr("Black is ahead by {1}", std::to_string(-m)) : tr("Pieces are even"), 17, theme.dim, false);
			if (!over && g.canClaimDraw()) say(tr("Draw possible"), 17, theme.accent, true);
			drawKeys(p);
		}
	}
	std::unique_ptr<Screen> localScreen(App& a) { return std::make_unique<Local>(a); }
}
