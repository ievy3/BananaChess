#include "app.h"
#include "applog.h"
#include "clock.h"
#include "lang.h"
#include "lichess/api.h"
#include "net/address.h"
#include "theme.h"
#include "ui/tiles.h"
#include <algorithm>

namespace app
{
	std::string rivalText(const Playing& g)
	{
		if (g.computer) return tr("Level {1}", std::to_string(g.level));
		return (g.rival.empty() ? std::string(tr("Anonymous")) : g.rival) + (g.rating ? "  " + std::to_string(g.rating) : "");
	}

	App::App(Panel& t, Panel& b, const Pieces& tp, const Pieces& bp, Uint32 ev, Uint32 ed) : top(t), bottom(b), topPieces(tp), bottomPieces(bp), evStream(ev), evDone(ed) {}

	void App::start(const std::string& dir)
	{
		store.load(dir);
		setTheme(store.set.light);
		setBoard(store.set.board);
		piecesNow = store.set.pieces;
		speak();
		lastWifi = wifi = localAddress();
		logf("wifi: %s", wifi.empty() ? "no address yet" : "connected");
		wifiAt = bootMs() + 2000;
		api.start(evDone);
		accounts.start(dir, &api, [this](const std::string& s) { if (!screen->told(s)) toast(s, s.size() > 90 ? 12000 : 5000); }, [this] { refresh(); });
		solves.start(dir, [this](const std::string& path, const std::string& body, Solves::Then then) { solvesToken = accounts.now().token; lichess("POST", path, body, std::move(then)); },
			[this](int rating, bool guess) { accounts.puzzleRating(solvesToken, rating, guess); refresh(); }, [this] { accounts.noPuzzles(solvesToken); });
		sounds.level(store.set.sounds);
		aside.start(evDone);
		std::string program;
		if (char* base = SDL_GetBasePath()) { program = base; SDL_free(base); }
#ifdef APP_TEST_HOOKS
		if (const char* e = getenv("APP_TEST_PROGRAM")) program = e;
#endif
		updater.start(program, &aside, [this](const std::string& s, int ms) { toast(s, ms); }, [this] { refresh(); });
		screen = homeScreen(*this);
	}

	void App::freshLines() { cutLine(); api.run([](Http& h) { h.forget(); return Jobs::Done(); }); }

	void App::end()
	{
		next.reset();
		screen.reset();
		seekCancel();
		events.stop();
		// a move that's just been made still goes out
		for (const int64_t t = bootMs() + 1500; *underway && bootMs() < t && online() && !restUntil();) SDL_Delay(10);
		solves.save();
		hunt.stop();
		api.stop();
		aside.stop();
		sounds.close();
		if (drawn.n) logf("drawing: %d times, %.1f ms on average, %.1f at most", drawn.n, drawn.all / 1000.0 / drawn.n, drawn.most / 1000.0);
	}

	Request App::request(const std::string& method, const std::string& path) const
	{
		Request q;
		q.method = method;
		q.url = server("https://lichess.org") + path;
		q.headers = {bearer(accounts.now().token)};
		return q;
	}

	void App::lichess(const std::string& method, const std::string& path, const std::string& body, std::function<void(const HttpResult&)> then)
	{
		Request q = request(method, path);
		q.body = body;
		if (!body.empty() && body[0] == '{') q.headers.push_back("Content-Type: application/json");
		// (a move that comes twice is refused the second time. Anything else would be done twice: two moves back, two games)
		q.line = lineNow();
		q.once = path.find("/move/") == path.npos;
		++*underway;
		api.run([this, q, n = underway, token = accounts.now().token, then = std::move(then)](Http& h) {
			const HttpResult r = ask(h, q);
			--*n;
			return [this, r, token, then] {
				if (r.status == 401) accounts.refused(token, apiError(r.body));
				then(r);
			};
		});
	}

	void App::fetch(const std::string& path, std::function<void(const HttpResult&)> then)
	{
		Request q;
		q.url = server("https://lichess.org") + path;
		q.line = lineNow();
		api.run([q, then = std::move(then)](Http& h) { return [r = ask(h, q), then] { then(r); }; });
	}

	int64_t App::mayStart(int64_t now) const
	{
		// (four, so that a game begun in a browser meanwhile has its place too)
		const size_t n = starts.size();
		return n >= 4 && now - starts[n - 4] < 60000 ? starts[n - 4] + 60000 : 0;
	}

	void App::enter(const std::string& game)
	{
		entered.insert(game);
		go(onlineScreen(*this, game));
	}

	void App::pursue()
	{
		const std::string token = accounts.now().token;
		for (auto& a : seeker.acts())
			switch (a.kind)
			{
				case Seeker::Act::Ask:
					lichess("GET", "/api/account/playing?nb=50", "", [this, n = a.number](const HttpResult& r) {
						const auto l = r.ok() ? readPlayingList(r.body) : std::nullopt;
						if (!l) logf("seek: which games go on: %ld %s", r.status, r.error.c_str());
						seeker.games(n, !!l, l ? *l : std::vector<Playing>(), bootMs());
						pursue();
					});
					break;
				case Seeker::Act::Open:
				{
					Request r = request("POST", "/api/board/seek");
					r.body = seeker.wish().form();
					r.timeoutMs = 15000;
					Stream::Rule rule;
					rule.name = "seek";
					rule.idleMs = 30000;
					rule.once = true;
					started();
					hunt.start(r, rule, streamNews());
					hunting = true;
					break;
				}
				case Seeker::Act::Withdraw:
					lichess("DELETE", "/api/board/seek", "", [this, n = a.number](const HttpResult& r) {
						logf("seek: withdrawn: %ld %s", r.status, r.error.c_str());
						seeker.done(n, r.status && r.status != 429 && r.status < 500, bootMs());
						pursue();
					});
					break;
				case Seeker::Act::Close:
					hunt.stop();
					hunting = false;
					break;
			}
		const std::string id = seeker.found();
		if (!id.empty()) { logf("seek: a game has begun"); sound(Sounds::Begin); enter(id); quietTill = bootMs() + 400; }
	}

	void App::askQuit()
	{
		if (!screen->clockRuns() || bootMs() < quitAsked + 5000) { quit = true; return; }
		quitAsked = bootMs();
		toast(tr("The game's clock runs on. Once more: quit"), 5000);
	}

	void App::hear(bool anew, bool eager)
	{
		const int64_t now = bootMs();
		const std::string& token = accounts.now().token;
		if (token != heardFor)
		{
			events.stop();
			games.clear();
			entered.clear();
			changes.clear();
			seekCancel();
			hunt.stop();
			hunting = false;
			seeker = {};
			heardFor = token;
			hearing = false;
			hearAt = 0;
			refresh();
		}
		if (token.empty()) return;
		if (screen->events() || seeker.wants(now)) idleSince = 0;
		else if (!idleSince) idleSince = now;
		// (closed only after a while: going in and out of TV must not open it over and over)
		if (hearing && idleSince && now - idleSince > 30000) { events.stop(); hearing = false; }
		if (anew) hearAt = 0;
		if ((hearing && !anew) || (!hearing && idleSince) || now < hearAt || (!hearing && !online())) return;
		Request r = request("GET", "/api/stream/event");
		r.timeoutMs = 15000;
		Stream::Rule rule;
		rule.name = "events";
		rule.idleMs = 20000;
		rule.again = {2000, 5000, 10000, 20000, 30000};
		rule.openings = openings;
		rule.pauseMs = 600000;
		rule.alone = true;
		games.anew();
		events.start(r, rule, streamNews(), eager);
		hearing = true;
	}

	void App::news()
	{
		if (!screen) return;
		bool changed = false;
		for (auto& l : events.take())
		{
			games.open(l.connection, l.at);
			const auto e = readAccountEvent(l.text);
			if (!e) { logf("events: a line that can't be read, %zu bytes", l.text.size()); continue; }
			if (e->kind != AccountEvent::Other) logf("events: a game %s, against %s, %s", e->kind == AccountEvent::Start ? "goes on" : "is over", e->game.computer ? "the computer" : "somebody", e->game.timed ? "with clocks" : "without");
			changed = games.take(*e) || changed;
			if (e->kind == AccountEvent::Finish) changes[e->game.id] = e->change;
			else if (e->kind == AccountEvent::Start) seeker.start(e->game, bootMs());
		}
		const Stream::State s = events.state();
		if (s.phase == Stream::State::Open) games.open(s.connection, bootMs());
		else if (s.phase == Stream::State::Refused)
		{
			events.stop();
			hearing = false;
			hearAt = bootMs() + 600000;
			if (!s.status) toast(tr("Another device uses this sign-in too. Games begun there aren't seen here."), 6000);
			else if (s.status == 401) accounts.refused(heardFor, s.why);
		}
		seeker.listening(hearing && s.phase == Stream::State::Open);
		if (hunting)
		{
			const Stream::State h = hunt.state();
			if (h.phase == Stream::State::Ended) { hunting = false; seeker.ended(h.clean, bootMs()); }
			else if (h.phase == Stream::State::Refused)
			{
				hunting = false;
				if (h.status == 401) accounts.refused(heardFor, h.why);
				if (seeker.phase() == Seeker::Looking) seeker.refused(h.status, h.why);	// (else it was the one before)
			}
		}
		seeker.tick(bootMs());
		pursue();
		if (changed) refresh();
		screen->news();
		arrive();
		settle();
	}

	void App::arrive()
	{
		if (next || !screen->welcomes()) return;
		for (auto& g : games.list())
			if (g.timed && !entered.count(g.id)) { sound(Sounds::Begin); enter(g.id); quietTill = bootMs() + 400; return; }
	}

	void App::speak()
	{
		const std::string code = useLanguage(store.set.text);
		top.shapesFor(code);
		bottom.shapesFor(code);
	}

	std::function<void()> App::streamNews() const
	{
		return [ev = evStream] { SDL_Event e = {}; e.type = ev; SDL_PushEvent(&e); };
	}

	void App::settle()
	{
		while (next)
		{
			auto to = std::move(next);
			screen = std::move(to);
			held = Button::None;
			deaf = true;
			backDown = false;
			turnedAt = bootMs();
			refresh();
		}
	}

	void App::press(Button b, bool down)
	{
		if (!down) { if (b == held) held = Button::None; return; }
		const bool arrow = b == Button::Up || b == Button::Down || b == Button::Left || b == Button::Right;
		held = arrow ? b : Button::None;
		heldAt = repeatAt = bootMs();
		if ((b == Button::A || b == Button::B) && heldAt < quietTill) return;
		sound(b == Button::A || b == Button::X || b == Button::Y || b == Button::Start ? Sounds::Choose : b == Button::B ? Sounds::Back : Sounds::Move);
		screen->press(b);
		bottom.dirty = true;
		settle();
		play();
	}

	void App::pointer(Pointer::Kind kind, float x, float y)
	{
		if (kind == Pointer::Down) deaf = bootMs() < quietTill;
		if (deaf) return;
		const int px = (int)(x * W), py = (int)(y * H);
		// the way back at a page's top: as B
		const SDL_Rect& r = bottom.back;
		const bool on = px >= r.x && py >= r.y && px < r.x + r.w && py < r.y + r.h;
		if (kind == Pointer::Down) backDown = on;
		if (backDown)
		{
			if (kind != Pointer::Up) return;
			backDown = false;
			if (on) { press(Button::B, true); press(Button::B, false); }
			return;
		}
		const unsigned ran = Tiles::ran;
		if (screen->pointer(kind, px, py)) bottom.dirty = true;
		if (Tiles::ran != ran) sound(Sounds::Choose);
		settle();
		play();
	}

	void App::play()
	{
		sounds.play(heard);
		heard = Sounds::None;
	}

	void App::lid(bool closed)
	{
		if (shut != closed) screen->lid(closed);
		shut = closed;	// (with the handheld's lid sleep off the app goes on, and so do its connections: only the drawing rests)
		if (closed) solves.keep(INT64_MAX);	// (it may sleep now)
		held = Button::None;
		if (!closed) refresh();
	}

	void App::woke()
	{
		held = Button::None;
		lastWifi = wifi = localAddress();
		wifiAt = bootMs() + 2000;
		freshLines();
		seeker.severed(bootMs());
		if (hearing) hear(true, true);
		screen->reconnect(true);
		refresh();
	}

	void App::lookAtWifi()
	{
		const std::string now = localAddress();
		if (now == wifi) return;
		const bool back = !now.empty();
		logf("wifi: %s", !back ? "the address is gone" : now == lastWifi ? "the address is back" : "a new address");
		wifi = now;
		if (back) { lastWifi = now; freshLines(); seeker.severed(bootMs()); if (hearing) hear(true); screen->reconnect(false); }
		refresh();
	}

	void App::tick()
	{
		const int64_t now = bootMs();
		if (held != Button::None && now - heldAt >= 350 && now - repeatAt >= 75) { repeatAt = now; sound(Sounds::Move); screen->press(held); bottom.dirty = true; settle(); }
		if (now >= wifiAt) { wifiAt = now + 2000; lookAtWifi(); if (online() && !shut && !screen->playing()) accounts.look(now); }
		if (toastUntil && now >= toastUntil) { toastUntil = 0; bottom.dirty = true; }
		screen->tick(now);
		settle();
		hear();
		if (games.tick(now)) refresh();
		seeker.tick(now);
		pursue();
		arrive();
		settle();
		if (const Account& who = accounts.now(); online() && !shut && !screen->playing() && !accounts.leaving()) solves.tick(now, who.puzzles ? who.id : "");
		if (!bottom.dirty) solves.keep(now);
		updater.tick(now, store.set.updates, !screen->playing() && !screen->clockRuns() && !seeker.busy(), online());
		play();
		// what moves by itself
		if (shut) return;
		for (Panel* p : {&top, &bottom})
			if (p->again && SDL_GetTicks() - p->shownAt >= (Uint32)p->again) p->dirty = true;
	}

	int App::waitMs() const
	{
		if (!shut && (top.dirty || bottom.dirty)) return 0;
		const int64_t now = bootMs();
		// (with the lid shut nothing is drawn, so what a screen waits to draw never comes: only looked at now and then)
		int64_t wait = std::min<int64_t>(shut ? 250 : screen->waitMs(now), wifiAt - now);
		if (held != Button::None) wait = std::min<int64_t>(wait, 20);
		if (const int64_t t = games.nextTick()) wait = std::min(wait, t - now);
		if (const int64_t t = seeker.nextTick()) wait = std::min(wait, t - now);
		if (toastUntil) wait = std::min(wait, toastUntil - now);
		for (const Panel* p : {&top, &bottom})
			if (p->again && !shut) wait = std::min<int64_t>(wait, std::max<int64_t>(p->again, 8));
		return (int)std::clamp<int64_t>(wait, 1, 1000);
	}

	void App::toast(const std::string& s, int ms)
	{
		toastText = s;
		if (!toastUntil) toastAt = bootMs();
		toastUntil = bootMs() + ms;
		bottom.dirty = true;
	}

	void App::draw()
	{
		if (shut) return;
		const int64_t now = bootMs();
		// another screen comes out of the ground's colour, rather than all at once
		auto appear = [&](Panel& p) {
			const float t = (now - turnedAt) / 130.f;
			if (t >= 1) return;
			p.fill(0, 0, W, H, fade(mix(theme.bg, theme.low, .5f), (int)(230 * (1 - t) * (1 - t))));
			p.again = 1;
		};
		const Uint64 began = SDL_GetPerformanceCounter();
		const bool any = top.dirty || bottom.dirty;
		if (top.dirty)
		{
			top.begin(theme.bg, theme.low);
			screen->drawTop(top);
			appear(top);
			top.present();
		}
		if (bottom.dirty)
		{
			bottom.begin(theme.bg, theme.low);
			screen->drawBottom(bottom);
			appear(bottom);
			if (toastUntil)
			{
				// (it comes up from below)
				const float t = std::min(1.f, (now - toastAt) / 160.f);
				if (t < 1) bottom.again = 1;
				const auto lines = bottom.wrap(toastText, 17, W - 110, 5);
				int w = 0, y = H - 40 - (int)lines.size() * 26 + (int)((1 - t) * (1 - t) * 40);
				const int h = 20 + (int)lines.size() * 26;
				for (auto& l : lines) w = std::max(w, std::min(W - 32, bottom.width(l, 17) + 74));
				const int x = (W - w) / 2;
				bottom.shadow(x, y + 5, w, h, 16, 22, {0, 0, 0, 150});
				bottom.round(x, y, w, h, 16, theme.light ? SDL_Color{44, 56, 49, 255} : theme.ink);
				const SDL_Color ink = theme.light ? SDL_Color{250, 247, 238, 255} : SDL_Color{27, 36, 32, 255};
				bottom.icon(Icon::Info, x + 16, y + (h - 26) / 2, 26, theme.light ? SDL_Color{246, 204, 110, 255} : SDL_Color{40, 112, 80, 255});
				y += 8;
				for (auto& l : lines) { bottom.label(x + 54, y, l, 17, w - 70, ink); y += 26; }
			}
			bottom.present();
		}
		if (any)
		{
			const int us = (int)((SDL_GetPerformanceCounter() - began) * 1000000 / SDL_GetPerformanceFrequency());
			drawn.n++;
			drawn.all += us;
			drawn.most = std::max(drawn.most, us);
		}
		play();	// (a piece that has just been seen to move)
	}
}
