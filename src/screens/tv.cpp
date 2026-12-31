// Lichess TV: the game shown on a channel, move by move, on the top panel; the channels on the bottom one. Needs no account.
#include "app.h"
#include "applog.h"
#include "clock.h"
#include "lang.h"
#include "lichess/stream.h"
#include "lichess/tv_game.h"
#include "theme.h"
#include "ui/board_view.h"
#include "ui/game_look.h"
#include "ui/tiles.h"
#include <algorithm>

namespace app
{
	namespace
	{
		// the ones with ordinary chess
		const struct { const char *key, *name; } CHANNELS[] = {{"best", N_("Top rated")}, {"bullet", N_("Bullet")}, {"blitz", N_("Blitz")}, {"rapid", N_("Rapid")},
			{"classical", N_("Classical")}, {"bot", N_("Bots")}, {"computer", N_("Computer")}};
		constexpr int COUNT = sizeof CHANNELS / sizeof *CHANNELS;

		class Tv : public Screen
		{
		public:
			explicit Tv(App& a) : Screen(a)
			{
				for (int i = 0; i < COUNT; i++)
				{
					if (a.store.set.tv == CHANNELS[i].key) channel = i;
					tiles.all.push_back({{16 + i % 2 * 308, 72 + i / 2 * 100, 300, 92}, tr(CHANNELS[i].name), "", [this, i] { tune(i, 0); }, 21});
					const Icon ICONS[] = {Icon::Trophy, Icon::Bolt, Icon::Bolt, Icon::Clock, Icon::Cup, Icon::Robot, Icon::Robot};
					tiles.all.back().with(ICONS[i]);
				}
				tiles.chosen = channel;
				open(false);
			}
			void press(Button b) override
			{
				if (b == Button::B) app.go(homeScreen(app));
				// (pressed several times over, only the last one is asked for)
				else if (b == Button::L || b == Button::R) { tune((channel + (b == Button::R ? 1 : COUNT - 1)) % COUNT, 400); tiles.chosen = channel; }
				else tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void reconnect(bool) override { if (openAt) return; game.lost(bootMs() - TvGame::CLOCKS); open(true); }
			void news() override
			{
				for (auto& l : stream.take())
				{
					const auto e = readTv(l.text);
					if (!e) { logf("tv: a line that can't be read, %zu bytes", l.text.size()); continue; }
					game.take(*e, l.at);
				}
				state = stream.state();
				if (state.phase != Stream::State::Open) game.lost(bootMs());
				app.top.dirty = true;
			}
			void tick(int64_t now) override
			{
				if (openAt && now >= openAt) open(false);
				if (now >= changeAt) app.top.dirty = true;
			}
			int waitMs(int64_t now) const override
			{
				int64_t to = changeAt;
				if (openAt) to = std::min(to, openAt);
				return (int)std::clamp<int64_t>(to - now, 0, 1000);
			}
			void drawTop(Panel& p) override;
			void drawBottom(Panel& p) override
			{
				for (int i = 0; i < COUNT; i++) tiles.all[i].on = i == channel;
				drawHead(p, "TV", tr("B  Back"));
				tiles.draw(p);
			}

		private:
			void tune(int to, int wait)
			{
				if (to == channel && !openAt && state.phase != Stream::State::Refused) return;
				channel = to;
				app.store.set.tv = CHANNELS[to].key;
				app.store.save();
				stream.stop();
				state = {};
				state.phase = Stream::State::Opening;
				game = {};
				slide = {};
				if (wait) openAt = bootMs() + wait;
				else open(false);
				app.refresh();
			}
			void open(bool eager)
			{
				openAt = 0;
				Request r;
				r.url = server("https://lichess.org") + "/api/tv/" + CHANNELS[channel].key + "/feed";
				r.timeoutMs = 15000;
				Stream::Rule rule;
				rule.name = std::string("tv ") + CHANNELS[channel].key;
				rule.again = {2000, 5000, 10000, 30000};
				stream.start(r, rule, app.streamNews(), eager);
				state = stream.state();
				app.top.dirty = true;
			}
			std::string status(int64_t now) const;
			void drawPlayer(Panel& p, int y, bool isWhite, int64_t now);

			Tiles tiles;
			Stream stream;
			Stream::State state;
			int channel = 0;
			int64_t openAt = 0;	// a channel chosen just now is asked for then; 0: it has been
			int64_t changeAt = 0;	// when the top panel looks different by itself
			TvGame game;
			Slide slide;
		};

		std::string Tv::status(int64_t now) const
		{
			using S = Stream::State;
			const std::string left = std::to_string(std::max<int64_t>(1, (state.until - now + 999) / 1000));
			if (state.phase == S::Open) return game.known ? "" : tr("Waiting for a game");
			if (state.phase == S::Refused) return state.status == 404 ? tr("This channel can't be found. A: try again") : tr("Lichess refused ({1}). A: try again", std::to_string(state.status));
			if (state.phase == S::Waiting && state.busy) return tr("Lichess asks for a pause: {1} s", left);
			if (!app.online()) return tr("No Wi-Fi");
			if (state.phase == S::Waiting && state.clock) return tr("Waiting for the clock to be set");
			if (game.quiet(now)) return "";
			if (state.phase == S::Waiting) return tr("Connection lost. Again in {1} s", left);
			return tr("Connecting");
		}

		void Tv::drawPlayer(Panel& p, int y, bool isWhite, int64_t now)
		{
			const TvPlayer& who = isWhite ? game.about.white : game.about.black;
			const TvClock& clock = isWhite ? game.white : game.black;
			const bool turn = game.board.whiteToMove == isWhite;
			const SDL_Color ink = turn ? theme.onAccent : theme.ink, dim = turn ? theme.onAccent : theme.dim;
			if (turn) { p.shadow(486, y + 3, 148, 150, 14, 12, theme.shade); p.round(486, y, 148, 150, 14, theme.accent, theme.accentLow); }
			else drawCard(p, 486, y, 148, 150);
			drawSide(p, app.topPieces, 506, y + 22, 13, isWhite);
			std::string about = who.title;
			if (who.computer) about = tr("Level {1}", std::to_string(who.computer));
			else if (who.rating) about += (about.empty() ? "" : "  ") + std::to_string(who.rating);
			p.label(526, y + 10, about, 16, 102, dim);
			// a name is one word of up to 20 letters or so: in two lines where it doesn't fit in one
			const std::string name = who.computer ? tr("Computer") : who.name.empty() ? tr("Anonymous") : who.name;
			if (p.width(name, 18, true) <= 132) p.text(494, y + 42, name, 18, ink, true);
			else
			{
				int at = y + 37;
				for (auto& l : p.wrap(name, 15, 130, 2, true)) { p.text(494, at, l, 15, ink, true); at += 21; }
			}
			const int left = clock.left(now);
			if (left < 0 || !game.clocks(now)) return;
			const bool low = left < 20;
			// (few seconds left are shown by a line under them too, not by the colour alone)
			p.label(494, y + 82, TvClock::text(left), 38, 132, low && !turn ? theme.warn : ink, true, 0);
			if (low) p.fill(510, y + 138, 100, 4, turn ? theme.onAccent : theme.warn);
		}

		void Tv::drawTop(Panel& p)
		{
			const int64_t now = bootMs();
			BoardLook look;
			look.blackBelow = game.known && game.about.blackBelow;
			look.last = game.last;
			slide.see(game.board, look.last);
			drawBoard(p, app.topPieces, game.board, look, &slide);
			if (game.known)
			{
				drawPlayer(p, 4, look.blackBelow, now);
				drawPlayer(p, 326, !look.blackBelow, now);
			}
			const std::string say = status(now);
			const auto lines = p.wrap(say, 16, 140, 4);
			int y = 240 - (30 + (int)lines.size() * 23) / 2;
			p.label(486, y, tr(CHANNELS[channel].name), 20, 148, theme.ink, true, 0);
			y += 32;
			for (auto& l : lines) { p.label(486, y, l, 16, 148, theme.warn, false, 0); y += 23; }

			// next: a clock's next second, or one of a wait
			int64_t to = now + 60000;
			for (const TvClock* c : {&game.white, &game.black})
				if (const int ms = c->msToNext(now); ms >= 0) to = std::min(to, now + ms);
			if (state.phase == Stream::State::Waiting) to = std::min(to, now + std::max<int64_t>(20, (state.until - now) % 1000));
			if (const int64_t t = game.nextChange(now)) to = std::min(to, t);
			changeAt = to;
		}
	}
	std::unique_ptr<Screen> tvScreen(App& a) { return std::make_unique<Tv>(a); }
}
