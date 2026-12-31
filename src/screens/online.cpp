// A game on Lichess: the board and the clocks on the bottom panel, the moves on the top one, and what comes of it at the end.
// What may be sent and when is Session's; this is its stream, its buttons and its look.
#include "app.h"
#include "applog.h"
#include "game/session.h"
#include "lang.h"
#include "theme.h"
#include "ui/board_view.h"
#include "ui/game_look.h"
#include "ui/qr.h"
#include "ui/tiles.h"
#include <algorithm>

namespace app
{
	namespace
	{
		class Online : public Screen
		{
		public:
			Online(App& a, const std::string& id) : Screen(a), id(id), session(id, a.accounts.now().id)
			{
				qr.set("https://lichess.org/" + id);
				open(false);
				follow();
			}
			~Online() override
			{
				if (!session.known() || session.over() || !session.playable()) return;
				// (the account's events don't tell about moves, and the computer won't be long)
				Playing g;
				g.id = id;
				g.white = session.white();
				g.mine = session.ourTurn() || session.computer();
				g.computer = session.computer();
				g.level = session.them().computer;
				g.rival = session.them().name;
				g.rating = session.them().rating;
				g.timed = session.clock().timed;
				g.playable = true;
				g.board = session.position().now().board;
				g.last = session.position().now().last;
				app.games.put(g);
			}
			bool events() const override { return true; }
			bool playing() const override { return !session.over(); }
			bool clockRuns() const override { return session.known() && !session.over() && session.clock().timed; }

			void press(Button b) override
			{
				if (page != Page::None)
				{
					// (these come by themselves, under a thumb that means the board)
					if ((b == Button::A ? page != Page::Menu || changed : b == Button::B && page != Page::Menu) && bootMs() < askedAt + GUARD) return;
					if (page == Page::Problem) { if (b == Button::B) app.go(homeScreen(app)); else sheet.press(b); }
					else if (b == Button::B || b == Button::Start) turnTo(Page::None);
					else sheet.press(b);
					return;
				}
				if (!session.known()) { if (b == Button::B) app.go(homeScreen(app)); return; }
				if (ask != Ask::None)
				{
					// (a press meant for what was there just before doesn't answer it)
					if ((b == Button::A || b == Button::B) && bootMs() >= askedAt + GUARD) { answer(b == Button::A); return; }
					if (b != Button::L && b != Button::R) return;
					answer(false);
				}
				if (b == Button::L || b == Button::R) browse(b == Button::L ? -1 : 1);
				else if (b == Button::Start) turnTo(session.over() ? Page::Result : Page::Menu);
				else if (b == Button::Select) { if (session.clock().timed) { big = !big; app.top.dirty = true; } }
				else if (b == Button::X) flip();
				else if (b == Button::Y) { if (session.canTakeBack()) put(Ask::Back); else if (session.canOffer()) put(Ask::Draw); }
				else if ((b == Button::B || b == Button::A) && back()) browse(1 << 20);
				else { board.press(b); played(); }
			}

			bool pointer(Pointer::Kind k, int x, int y) override
			{
				// a finger that came down before the buttons changed, or right after, doesn't press the new ones
				if (k == Pointer::Down) deaf = (page != Page::None || x >= BoardInput::SIZE) && bootMs() < askedAt + GUARD;
				if (deaf) return false;
				if (page != Page::None) return sheet.pointer(k, x, y);
				const bool a = band.pointer(k, x, y);
				band.chosen = -1;	// (the d-pad is the board's)
				if (page != Page::None) return true;
				const bool b = board.pointer(k, x, y);
				played();
				return a || b;
			}

			void lid(bool closed) override { if (closed) board.cancel(); }
			void reconnect(bool slept) override
			{
				if (session.over() || page == Page::Problem) return;
				session.lost(true);
				open(slept);
				follow();
			}

			void news() override
			{
				for (auto& l : stream.take())
				{
					const auto e = readGame(l.text);
					if (e)
					{
						session.take(*e, l.at);
						// (opened once more for the rating alone)
						if (ended && e->kind == GameEvent::Full) { stream.stop(); changeAt = 0; app.refresh(); return; }
						continue;
					}
					logf("game: a line that can't be read, %zu bytes", l.text.size());
					// (it may have been a move: all of it once more, but not for ever)
					if (++broken <= 3) { session.lost(false); open(false); break; }
				}
				state = stream.state();
				if (!session.over() && page != Page::Problem)
				{
					if (state.phase == Stream::State::Refused)
					{
						session.lost(false);
						logf("game: refused: %ld %s", state.status, state.why.c_str());
						if (state.status == 401) app.accounts.refused(token, state.why);
						if (app.accounts.now()) trouble(tr("Lichess refused ({1}).", std::to_string(state.status)) + (state.why.empty() ? "" : " " + state.why));
					}
					else if (state.phase != Stream::State::Open) session.lost(false);
				}
				after();
			}

			void tick(int64_t now) override
			{
				if (!app.accounts.now()) { app.go(homeScreen(app)); return; }
				session.tick(now);
				after();
				if (changeAt && now >= changeAt)
				{
					changeAt = 0;
					if (!change() && !asked) { asked = true; changeAt = now + 10000; open(false); }
					else stream.stop();
				}
				if (resultAt && now >= resultAt)
				{
					resultAt = 0;
					if (page == Page::None && ask == Ask::None && !back()) { turnTo(Page::Result); sheet.chosen = 1; }
				}
				const std::string t = times(now);
				if (t != shownTimes) { shownTimes = t; app.top.dirty = true; if (page == Page::None) app.bottom.dirty = true; }
			}
			int waitMs(int64_t now) const override
			{
				int64_t w = 1000;
				if (const int ms = session.clock().msToNext(now); ms >= 0) w = std::min<int64_t>(w, ms);
				if (const int64_t t = session.nextTick()) w = std::min(w, t - now);
				if (const int64_t t = session.claimAt(); t > now) w = std::min(w, t - now);
				if (resultAt) w = std::min(w, resultAt - now);
				if (changeAt) w = std::min(w, changeAt - now);
				return (int)std::max<int64_t>(0, w);
			}

			void drawTop(Panel& p) override;
			void drawBottom(Panel& p) override;

		private:
			static constexpr int GUARD = 400;
			enum class Ask { None, Move, Back, Draw, Resign, Leave };
			enum class Offer { None, Back, Draw, Claim };	// what the opponent wants, or has left undone: it has the place beside the board, but not the A and B buttons
			enum class Page { None, Menu, Result, Problem };

			// what's shown: the game, or the game with the move that's being asked about
			const Position& shown() const { return ask == Ask::Move ? tried : session.position(); }
			bool back() const { return ply < shown().plies(); }

			Offer offer(int64_t now) const
			{
				return session.backAsked() ? Offer::Back : session.drawOffered() ? Offer::Draw : session.canClaim(now) ? Offer::Claim : Offer::None;
			}
			std::optional<int> change() const { const auto c = session.us().change; return c ? c : app.change(id); }

			void open(bool eager)
			{
				Request r = app.request("GET", "/api/board/game/stream/" + id);
				r.timeoutMs = 15000;
				Stream::Rule rule;
				rule.name = "game";
				rule.idleMs = 20000;
				// (a second without its stream and Lichess takes the player for gone)
				rule.again = {100, 1000, 2000, 4000, 8000, 15000};
				stream.start(r, rule, app.streamNews(), eager);
				state = stream.state();
			}

			// after anything may have changed: sends what's to be sent, says what went wrong, and looks at it all anew if it differs
			void after()
			{
				if (session.reopen()) open(false);
				for (auto& c : session.commands()) send(c);
				const auto n = session.notice();
				if (n == Session::Notice::Refused) app.toast(tr("Lichess refused that.") + std::string(session.why().empty() ? "" : " " + session.why()), 5000);
				else if (n == Session::Notice::Offered) app.toast(tr("The draw offer was sent."), 3000);
				else if (n == Session::Notice::Lost) app.toast(tr("That didn't get through. Try again."), 5000);
				if (!session.playable() && page != Page::Problem)
				{
					stream.stop();
					logf("game: can't be shown: %s", session.game().variant.c_str());
					trouble(tr("This app can't show this game."));
					return;
				}
				if (session.over() && !ended)
				{
					ended = true;
					app.sound(Sounds::End);
					logf("game: over, %s, %d, %zu half-moves", session.status().c_str(), session.result(), session.position().plies());
					stream.stop();
					state = {};
					app.games.remove(id);
					ask = Ask::None;
					askedAt = bootMs();
					board.cancel();
					if (page == Page::Menu) page = Page::None;
					resultAt = bootMs() + 1500;	// (the last move is to be seen)
					if (session.game().rated && session.status() != "aborted" && session.status() != "noStart") changeAt = bootMs() + 3000;
				}
				const std::string now = session.position().moves() + (session.canPlay() ? "|p" : "|") + (session.sending() ? "s" : "") + (session.busy() ? "b" : "") + (session.canTakeBack() ? "t" : "")
					+ (session.canResign() ? "r" : "") + (session.canAbort() ? "a" : "") + (session.over() ? "o" : "") + (session.connected() ? "c" : "") + (session.known() ? "k" : "") + (session.canOffer() ? "d" : "") + (session.offering() ? "f" : "") + (session.canAnswerBack() ? "y" : "") + (session.canAnswerDraw() ? "w" : "") + std::to_string((int)offer(bootMs()));
				if (now == looked) return;
				const bool moved = now.substr(0, now.find('|')) != looked.substr(0, looked.find('|'));
				looked = now;
				// what was being asked about is something else now
				if (ask == Ask::Move && (moved || !session.canPlay())) unask();
				if (ask == Ask::Back && !session.canTakeBack()) unask();
				if (ask == Ask::Draw && !session.canOffer()) unask();
				if (ask == Ask::Resign && (!session.canResign() || asksAbort != session.canAbort())) unask();
				follow(!moved);
				if (page == Page::Menu)
				{
					// (what was chosen stays chosen, wherever it is now; and a press meant for the old list does nothing)
					const auto old = sheet.all;
					fillSheet();
					if (!std::equal(old.begin(), old.end(), sheet.all.begin(), sheet.all.end(), [](const Tile& x, const Tile& y) { return x.title == y.title; }))
					{
						askedAt = bootMs();
						changed = true;
						sheet.cancel();
					}
				}
			}
			void unask() { ask = Ask::None; askedAt = bootMs(); }

			void send(const Session::Command& c)
			{
				static const char* const NAMES[] = {"move", "takeback", "resign", "abort", "draw", "no draw", "no takeback", "claim"};
				static const char* const PATHS[] = {"/move/", "/takeback/yes", "/resign", "/abort", "/draw/yes", "/draw/no", "/takeback/no", "/claim-victory"};
				const std::string path = "/api/board/game/" + id + PATHS[c.kind] + c.uci;
				app.lichess("POST", path, "", mine([this, c, t = bootMs()](const HttpResult& r) {
					const int64_t now = bootMs();
					if (!r.ok() || now - t > 1000) logf("game: %s: %ld after %lld ms %s", NAMES[c.kind], r.status, (long long)(now - t), r.status ? apiError(r.body).c_str() : r.error.c_str());
					session.answer(c.number, r.status, apiError(r.body), now);
					after();
				}));
			}

			void follow(bool stay = false)
			{
				if (!stay || ply > shown().plies()) ply = shown().plies();
				board.turn(session.white() == flipped);
				const bool can = session.canPlay() && ask == Ask::None && !back();
				const std::string now = session.position().moves() + (can ? "+" : "-");
				// (what's being done on the board goes on as long as it can)
				if (now != onBoard) { onBoard = now; board.show(session.position(), can); }
				buttons();
				app.refresh();
			}

			void buttons()
			{
				Tiles b;
				b.chosen = -1;
				auto add = [&](int x, int y, int w, const std::string& s, Icon i, std::function<void()> f, bool main = false, bool off = false) {
					b.all.push_back({{x, y, w, 72}, s, "", std::move(f), 17, false, off});
					Tile& t = b.all.back();
					t.small = true;
					t.icon = i;
					t.main = main;
				};
				add(486, 84, 71, "", Icon::Left, [this] { browse(-1); });
				add(563, 84, 71, "", Icon::Right, [this] { browse(1); });
				add(486, 164, 71, tr("Flip"), Icon::Flip, [this] { flip(); });
				// (lit: there's something in it that has no place here now)
				const Offer o = offer(bootMs());
				const bool hidden = o != Offer::None && (ask != Ask::None || back());
				const Offer here = hidden ? Offer::None : o;
				add(563, 164, 71, tr("Menu"), Icon::Menu, [this] { turnTo(session.over() ? Page::Result : Page::Menu); }, hidden);
				if (ask != Ask::None)
				{
					add(486, 324, 71, tr("No"), Icon::Close, [this] { answer(false); });
					add(563, 324, 71, tr("Yes"), Icon::Check, [this] { answer(true); }, true);
				}
				else if (o != Offer::None && !hidden)
				{
					if (o == Offer::Claim) add(486, 324, 148, tr("Claim the win"), Icon::Trophy, [this] { session.claim(bootMs()); after(); }, true);
					else
					{
						add(486, 324, 71, tr("No"), Icon::Close, [this, o] { reply(o, false); });
						add(563, 324, 71, tr("Yes"), Icon::Check, [this, o] { reply(o, true); }, true, o == Offer::Back ? !session.canAnswerBack() : !session.canAnswerDraw());
					}
				}
				else
				{
					if (!session.known() || session.over()) add(486, 244, 148, tr("Home"), Icon::Home, [this] { app.go(homeScreen(app)); });
					else
					{
						if (session.computer()) add(486, 244, 71, tr("Undo"), Icon::Undo, [this] { if (session.canTakeBack()) put(Ask::Back); }, false, !session.canTakeBack());
						else add(486, 244, 71, session.offering() ? tr("Offered") : tr("Draw"), Icon::Draw, [this] { if (session.canOffer()) put(Ask::Draw); }, false, !session.canOffer());
						add(563, 244, 71, session.canAbort() ? tr("Call off") : tr("Resign"), session.canAbort() ? Icon::Close : Icon::Flag, [this] { if (session.canResign()) put(Ask::Resign); }, false, !session.canResign());
					}
					if (back()) add(486, 324, 148, tr("To the present"), Icon::Again, [this] { browse(1 << 20); }, true);
				}
				// (the same ones as before stay, with a finger that's on one of them)
				const bool same = b.all.size() == band.all.size() && std::equal(b.all.begin(), b.all.end(), band.all.begin(), [](const Tile& x, const Tile& y) { return x.title == y.title && x.r.x == y.r.x && x.r.y == y.r.y && x.off == y.off && x.main == y.main; });
				// (No and Yes look the same whatever they are the answer to)
				if (same && here == offered && ask == bandAsk) return;
				bandAsk = ask;
				if (here != offered) { offered = here; askedAt = bootMs(); }	// (a finger that meant the button before)
				band = std::move(b);
			}

			void reply(Offer o, bool yes)
			{
				if (offer(bootMs()) != o) return;
				if (o == Offer::Back) session.answerBack(yes, bootMs());
				else if (o == Offer::Draw) session.answerDraw(yes, bootMs());
				after();
			}
			void put(Ask a)
			{
				ask = a;
				asksAbort = session.canAbort();
				askedAt = bootMs();
				board.cancel();
				follow();
			}
			void answer(bool yes)
			{
				const Ask was = ask;
				unask();
				if (yes && was == Ask::Leave) { app.go(homeScreen(app)); return; }
				if (yes && was == Ask::Move) session.play(move, bootMs());
				else if (yes && was == Ask::Back) session.takeBack(bootMs());
				else if (yes && was == Ask::Draw) session.offerDraw(bootMs());
				else if (yes && was == Ask::Resign) session.resign(bootMs());
				follow();
				after();
			}
			void played()
			{
				const std::string m = board.take();
				if (m.empty()) return;
				if (app.store.set.confirm)
				{
					move = m;
					tried = session.position();
					tried.play(m);
					put(Ask::Move);
					return;
				}
				session.play(m, bootMs());
				follow();
				after();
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

			void trouble(const std::string& s)
			{
				problem = s;
				turnTo(Page::Problem);
			}
			void turnTo(Page to)
			{
				page = to;
				changed = false;
				askedAt = bootMs();
				resultAt = 0;
				ask = Ask::None;
				board.cancel();
				follow(true);
				sheet = {};
				if (to != Page::None) fillSheet();
			}
			void fillSheet()
			{
				// (what was chosen stays chosen, wherever it is then)
				const std::string chosen = sheet.chosen < (int)sheet.all.size() ? sheet.all[sheet.chosen].title : std::string();
				sheet.all.clear();
				if (page == Page::Problem) { sheet.all.push_back({{16, 372, 608, 92}, tr("Home"), "", [this] { app.go(homeScreen(app)); }, 22}); sheet.all.back().with(Icon::Home); return; }
				if (page == Page::Result)
				{
					sheet.all = {
						{{16, 72, 300, 192}, tr("Play again"), session.computer() ? tr("Level {1}", std::to_string(session.them().computer)) : tr("Against somebody else"), [this] { again(); }, 24},
						{{324, 72, 300, 192}, tr("Look at the game"), "", [this] { turnTo(Page::None); }, 22},
						{{16, 272, 300, 192}, tr("On the phone"), showQr ? tr("Scan the code above") : tr("Show a code to scan"), [this] { showQr = !showQr; fillSheet(); app.refresh(); }, 22, showQr},
						{{324, 272, 300, 192}, tr("Home"), "", [this] { app.go(homeScreen(app)); }, 22}};
					sheet.all[0].with(Icon::Again).first();
					sheet.all[1].with(Icon::Eye);
					sheet.all[2].with(Icon::Phone);
					sheet.all[3].with(Icon::Home);
					return;
				}
				auto add = [&](Icon icon, const std::string& s, const std::string& sub, std::function<void()> f, bool off = false, int toggle = -1) {
					const int i = (int)sheet.all.size();
					sheet.all.push_back({{16 + i % 2 * 308, 72 + i / 2 * 100, 300, 92}, s, sub, std::move(f), 19, false, off});
					sheet.all.back().icon = icon;
					sheet.all.back().toggle = toggle;
				};
				const bool timed = session.clock().timed;
				bool offers = false;
				auto choice = [&](const char* no, const char* yes, bool can, bool (Session::*f)(bool, int64_t)) {
					offers = true;
					add(Icon::Check, yes, "", [this, f] { (session.*f)(true, bootMs()); turnTo(Page::None); after(); }, !can);
					add(Icon::Close, no, "", [this, f] { (session.*f)(false, bootMs()); turnTo(Page::None); after(); }, !can);
				};
				if (session.backAsked()) choice(tr("Refuse to take back"), tr("Let them take back"), session.canAnswerBack(), &Session::answerBack);
				if (session.drawOffered()) choice(tr("Refuse the draw"), tr("Accept the draw"), session.canAnswerDraw(), &Session::answerDraw);
				if (session.canClaim(bootMs())) { offers = true; add(Icon::Trophy, tr("Claim the win"), tr("The opponent has left"), [this] { session.claim(bootMs()); turnTo(Page::None); after(); }); }
				add(Icon::Board, tr("Back to the board"), "", [this] { turnTo(Page::None); });
				if (!session.computer()) add(Icon::Draw, tr("Offer a draw"), session.offering() ? tr("Offered") : tr("At most once in 10 moves"), [this] { if (session.canOffer()) { turnTo(Page::None); put(Ask::Draw); } }, !session.canOffer());
				else add(Icon::Undo, tr("Take back"), tr("Your last move and the answer to it"), [this] { if (session.canTakeBack()) { turnTo(Page::None); put(Ask::Back); } }, !session.canTakeBack());
				add(session.canAbort() ? Icon::Close : Icon::Flag, session.canAbort() ? tr("Call off") : tr("Resign"), "", [this] { if (session.canResign()) { turnTo(Page::None); put(Ask::Resign); } }, !session.canResign());
				if (!offers || !session.connected()) add(Icon::Wifi, tr("Connect anew"), session.connected() ? tr("Connected") : tr("Connecting again"), [this] { if (session.connected()) return; open(false); turnTo(Page::None); }, session.connected());
				if (!offers) add(Icon::Ask, tr("Ask before each move"), "", [this] { app.store.set.confirm = !app.store.set.confirm; app.store.save(); fillSheet(); }, false, app.store.set.confirm);
				if (!offers) add(Icon::Clock, tr("Big clocks"), timed ? "" : tr("No clock"), [this] { if (session.clock().timed) { big = !big; fillSheet(); app.refresh(); } }, !timed, timed ? (int)big : -1);
				add(Icon::Exit, tr("Leave"), timed ? tr("The clock runs on") : tr("It can be gone on with later"), [this] { if (!session.clock().timed) { app.go(homeScreen(app)); return; } turnTo(Page::None); put(Ask::Leave); });
				// (never by itself on what the opponent wants, which stands above)
				const auto find = [&](const std::string& s) { return std::find_if(sheet.all.begin(), sheet.all.end(), [&](const Tile& t) { return t.title == s; }); };
				auto i = find(chosen);
				if (i == sheet.all.end()) i = find(tr("Back to the board"));
				sheet.chosen = (int)(i - sheet.all.begin());
			}
			void again()
			{
				auto& s = app.store.set;
				const GameEvent& g = session.game();
				if (session.computer())
				{
					s.aiLevel = std::clamp(session.them().computer, 1, 8);
					if (!g.timed) s.aiTime = 0;
					else if (g.initial == 300000 && g.increment == 3000) s.aiTime = 1;
					else if (g.initial == 900000 && g.increment == 10000) s.aiTime = 2;
					app.store.save();
					app.go(aiScreen(app, true));
					return;
				}
				// (one with other clocks came from elsewhere)
				bool found = false;
				for (int i = 0; i < 4; i++)
					if (g.initial == SEEK_TIMES[i].minutes * 60000 && g.increment == SEEK_TIMES[i].increment * 1000) { found = true; s.seekTime = i; s.seekRated = g.rated; app.store.save(); }
				app.go(seekScreen(app, found));
			}

			// everything on the panels that changes with the time alone
			std::string times(int64_t now) const
			{
				std::string t = status(now) + "|" + waiting(now);
				if (session.known() && session.clock().timed) t += "|" + ChessClock::text(session.clock().left(true, now)) + "|" + ChessClock::text(session.clock().left(false, now));
				return t;
			}
			// what's wrong with the connection; "": nothing
			std::string status(int64_t now) const
			{
				using S = Stream::State;
				if (session.connected() || session.over() || page == Page::Problem) return "";
				const int64_t left = (state.until - now + 999) / 1000;
				if (state.phase == S::Waiting && state.busy) return tr("Lichess asks for a pause: {1} s", std::to_string(std::max<int64_t>(1, left)));
				if (!app.online()) return tr("No Wi-Fi");
				if (state.phase == S::Waiting && state.clock) return tr("Waiting for the clock to be set");
				if (state.phase == S::Waiting && left > 1) return tr("Connection lost. Again in {1} s", std::to_string(left));
				return session.known() ? tr("Connecting again") : tr("Connecting");
			}
			// what the opponent is waited for; "": just a move
			std::string waiting(int64_t now) const
			{
				auto s = [now](int64_t t) { return std::to_string(std::max<int64_t>(0, (t - now + 999) / 1000)); };
				if (const int64_t t = session.claimAt(); t > now) return tr("The opponent has left. The win can be claimed in {1} s", s(t));
				if (const int64_t t = session.firstBy()) return session.ourTurn() ? tr("Make your first move within {1} s", s(t)) : tr("The opponent's first move: {1} s", s(t));
				return "";
			}
			std::string offerText(int64_t now) const
			{
				const Offer o = offer(now);
				return o == Offer::Back ? tr("They ask to take a move back") : o == Offer::Draw ? tr("They offer a draw") : tr("The opponent has left");
			}
			std::string question(int64_t now) const
			{
				if (ask == Ask::Draw) return tr("Offer a draw?");
				if (ask == Ask::None) return offerText(now);
				if (ask == Ask::Move) return tr("{1}?", tried.san().back());
				if (ask == Ask::Back) return tr("Take the move back?");
				if (ask == Ask::Leave) return tr("Leave? The clock runs on.");
				return asksAbort ? tr("Call the game off?") : tr("Resign?");
			}
			std::string result() const
			{
				if (session.status() == "aborted" || session.status() == "noStart") return tr("Called off");
				return session.result() > 0 ? tr("You have won") : session.result() < 0 ? tr("You have lost") : tr("Drawn");
			}
			std::string reason() const
			{
				const std::string& s = session.status();
				const bool won = session.result() > 0;
				if (s == "mate") return tr("Checkmate");
				if (s == "resign") return won ? tr("The other side resigned") : tr("You resigned");
				if (s == "stalemate") return tr("Stalemate: no move is left, and the king isn't in check");
				if (s == "outoftime") return won ? tr("The other side's time has run out") : session.result() ? tr("Your time has run out") : tr("Time has run out, but the other side has too few pieces to win");
				if (s == "timeout") return won ? tr("The other side has left") : tr("You were away for too long");
				if (s == "draw") return tr("By agreement, by repeated moves or because nobody can win any more");
				if (s == "cheat") return tr("Lichess has ended the game");
				if (s == "insufficientMaterialClaim") return tr("Nobody can win any more");
				if (s == "aborted" || s == "noStart") return tr("It counts for nothing");
				return s;
			}
			std::string name(bool ours) const
			{
				const GameSide& s = ours ? session.us() : session.them();
				if (s.computer) return tr("Computer, level {1}", std::to_string(s.computer));
				if (s.name.empty()) return ours ? tr("You") : tr("Anonymous");
				return (s.title.empty() ? "" : s.title + " ") + s.name + (s.rating ? "  " + std::to_string(s.rating) + (s.guess ? "?" : "") : "");
			}

			const std::string id;
			const std::string token = app.accounts.now().token;
			Session session;
			Stream stream;
			Stream::State state;
			BoardInput board;
			Slide slide;
			Tiles band, sheet;	// beside the board; a page's
			Qr qr;
			Position tried;	// with the move asked about
			std::string move, problem, looked, onBoard, shownTimes;
			size_t ply = 0;	// what's shown: after so many moves
			Ask ask = Ask::None;
			Page page = Page::None;
			Offer offered = Offer::None;	// what the buttons beside the board are the answer to
			Ask bandAsk = Ask::None;
			int64_t changeAt = 0;	// when the rating's change is looked for again
			bool asked = false;	// that has been done
			int64_t askedAt = -GUARD, resultAt = 0;	// when the buttons last changed; when the result is turned to
			bool changed = false;	// the menu, while it was open
			int broken = 0;
			bool flipped = false, deaf = false, big = false, ended = false, showQr = false, asksAbort = false;
		};

		void Online::drawBottom(Panel& p)
		{
			const int64_t now = bootMs();
			if (page != Page::None)
			{
				drawHead(p, page == Page::Menu ? tr("Game") : page == Page::Result ? result() : tr("Something is wrong"), page == Page::Problem ? "" : tr("B  Back"));
				if (page == Page::Problem)
				{
					int y = 90;
					for (auto& l : p.wrap(problem, 20, W - 40, 6)) { p.text(20, y, l, 20, theme.warn); y += 30; }
					for (auto& l : p.wrap(tr("The code above leads to the game on Lichess."), 18, W - 40, 3)) { p.text(20, y + 10, l, 18, theme.ink); y += 27; }
				}
				sheet.draw(p);
				return;
			}
			const Moment& m = shown().at(ply);
			// (the board shown before the game is known isn't one a move was made on)
			const auto what = session.known() ? slide.see(m.board, m.last, board.dropped()) : Slide::Nothing;
			if (what != Slide::Nothing) app.sound(what == Slide::Taken ? Sounds::Take : Sounds::Piece);
			drawPlay(p, app.bottomPieces, m, board, &slide);
			band.draw(p);
			if (session.known())
				for (bool above : {true, false})
				{
					const bool white = above == board.blackBelow(), ours = white == session.white();
					Side s;
					s.white = white;
					s.turn = !session.over() && session.position().whiteToMove() == white;
					s.name = ours ? tr("You") : session.computer() ? tr("Computer") : tr("Opponent");
					s.clock = session.clock().timed;
					if (s.clock)
					{
						const int64_t left = session.clock().left(white, now);
						s.low = left < ChessClock::LOW;
						s.say = ChessClock::text(left);
					}
					drawSeat(p, app.bottomPieces, above ? 4 : 404, s);
				}
			if (ask != Ask::None || (offer(now) != Offer::None && !back()))
			{
				const auto lines = p.wrap(question(now), 17, 144, 3, true);
				int y = 280 - (int)lines.size() * 12;
				for (auto& l : lines) { p.label(486, y, l, 17, 148, theme.ink, true, 0); y += 24; }
			}
			else if (!back())
			{
				const std::string wrong = status(now), wait = waiting(now);
				const std::string s = !wrong.empty() ? wrong : session.over() ? result() : session.sending() ? tr("Sending") : session.busy() ? tr("Just a moment") : !wait.empty() ? wait : session.ourTurn() ? tr("Your move") : session.computer() ? tr("The computer is thinking") : tr("The opponent's move");
				const auto lines = p.wrap(s, 17, 144, 4, true);
				int y = 360 - (int)lines.size() * 12;
				for (auto& l : lines) { p.label(486, y, l, 17, 148, !wrong.empty() ? theme.warn : session.over() ? theme.accent : theme.ink, true, 0); y += 24; }
			}
		}

		void Online::drawTop(Panel& p)
		{
			const int64_t now = bootMs();
			if (page == Page::Problem || (page == Page::Result && showQr))
			{
				drawHead(p, page == Page::Result ? result() : tr("The game on Lichess"), "");
				const int y = qr.draw(p, 72, 330);
				p.label(20, y + 14, "lichess.org/" + id, 22, W - 40, theme.ink, true, 0);
				return;
			}
			if (!session.known())
			{
				app.topPieces.draw(p, 'N', 270, 110, 100);
				p.label(20, 226, status(now), 24, W - 40, theme.ink, true, 0);
				return;
			}
			const Position& g = shown();
			const std::string wrong = status(now);
			if (page == Page::Result)
			{
				BoardLook l;
				l.x = 296;
				l.y = 82;
				l.cell = 40;
				l.names = false;
				l.blackBelow = !session.white();
				l.last = g.now().last;
				l.check = g.now().check;
				drawHead(p, name(false), "");
				drawFrame(p, l.x, l.y, 320);
				drawBoard(p, app.topPieces, g.now().board, l);
				drawCard(p, 16, 72, 256, 340);
				const int won = session.result();
				p.disc(144, 122, 36, fade(won > 0 ? theme.accent : theme.ink, won > 0 ? 255 : 36));
				p.icon(won > 0 ? Icon::Trophy : won < 0 ? Icon::Flag : Icon::Draw, 122, 100, 44, won > 0 ? theme.onAccent : theme.ink);
				int y = 168;
				for (auto& s : p.wrap(result(), 26, 232, 2, true)) { p.label(28, y, s, 26, 232, won > 0 ? theme.accent : theme.ink, true, 0); y += 38; }
				if (const auto c = change())
				{
					const std::string s = tr("Rating {1}", (*c < 0 ? "\u2212" : "+") + std::to_string(std::abs(*c)));
					const int w = std::min(228, p.width(s, 18, true) + 32);
					p.round(144 - w / 2, y + 2, w, 36, 18, fade(theme.ink, 30));
					p.label(144 - w / 2 + 12, y + 6, s, 18, w - 24, theme.ink, true, 0);
					y += 46;
				}
				y += 6;
				for (auto& s : p.wrap(reason(), 16, 228, (378 - y) / 24)) { p.label(30, y, s, 16, 228, theme.ink, false, 0); y += 24; }
				p.label(30, 380, tr("{1} moves", std::to_string((g.plies() + 1) / 2)), 15, 228, theme.dim, false, 0);
				p.label(24, 438, name(true), 17, W - 48, theme.dim);
				return;
			}
			const bool white1 = board.blackBelow();	// the side above
			const ChessClock& clock = session.clock();
			for (bool above : {true, false})
			{
				const bool white = above == white1, turn = !session.over() && session.position().whiteToMove() == white;
				Side s;
				s.white = white;
				s.turn = turn;
				s.won = session.over() && session.result() && (session.result() > 0) == (white == session.white());
				s.name = name(white == session.white());
				s.clock = clock.timed;
				if (s.clock)
				{
					const int64_t left = clock.left(white, now);
					s.low = left < ChessClock::LOW && !s.won;
					s.say = ChessClock::text(left);
				}
				else s.say = s.won ? tr("Won") : turn ? (session.position().now().check >= 0 ? tr("In check") : tr("To move")) : "";
				s.taken = takenBy(white, g.at(ply).board);
				s.ahead = white ? g.at(ply).material : -g.at(ply).material;
				drawBand(p, app.topPieces, above ? 0 : 404, s);
			}
			if (big && clock.timed)
			{
				for (bool above : {true, false})
				{
					const bool white = above == white1;
					const int64_t left = clock.left(white, now);
					drawCard(p, 8, above ? 80 : 244, 624, 156);
					p.label(20, above ? 82 : 246, ChessClock::text(left), 100, W - 40, left < ChessClock::LOW ? theme.warn : clock.runs && clock.whiteMoves == white ? theme.ink : theme.dim, true, 0);
				}
				if (!wrong.empty()) { p.round(120, 224, 400, 34, 17, theme.bg); p.label(130, 228, wrong, 17, 380, theme.warn, true, 0); }
				return;
			}
			drawMoves(p, g.san(), ply);
			int y = 94;
			auto say = [&](const std::string& s, int size, SDL_Color c, bool bold) {
				app::say(p, y, s, size, c, bold);
			};
			if (session.over()) { say(result(), 24, theme.accent, true); say(reason(), 17, theme.ink, false); }
			if (!wrong.empty()) say(wrong, 17, theme.warn, true);
			if (const std::string s = waiting(now); !s.empty() && wrong.empty()) say(s, 17, theme.warn, true);
			if (offer(now) != Offer::None) say(offerText(now), 17, theme.accent, true);
			if (back()) say(tr("Half-move {1} of {2}", std::to_string(ply), std::to_string(g.plies())), 17, theme.warn, true);
			const GameEvent& about = session.game();
			const bool brief = session.over() && back();	// (there's room for so much above the buttons' names)
			if (!brief) say(clock.timed ? std::to_string(about.initial / 60000) + "+" + std::to_string(about.increment / 1000) : tr("No clock"), 17, theme.dim, false);
			if (!brief && !session.computer()) say(about.rated ? tr("Rated") : tr("Casual"), 17, theme.dim, false);
			const int m = g.at(ply).material;
			say(m > 0 ? tr("White is ahead by {1}", std::to_string(m)) : m < 0 ? tr("Black is ahead by {1}", std::to_string(-m)) : tr("Pieces are even"), 17, theme.dim, false);
			drawKeys(p);
		}
	}
	std::unique_ptr<Screen> onlineScreen(App& a, const std::string& game) { return std::make_unique<Online>(a, game); }
}
