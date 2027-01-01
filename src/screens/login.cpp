// Signing in with the phone: a QR code on the top panel, what to do on the bottom one. Lichess's own page is only ever on the phone.
#include "app.h"
#include "clock.h"
#include "lang.h"
#include "lichess/login.h"
#include "theme.h"
#include "ui/qr.h"
#include "ui/tiles.h"
#include <algorithm>

namespace app
{
	namespace
	{
		class LoginPage : public Screen
		{
		public:
			explicit LoginPage(App& a) : Screen(a) { fill(); renew(0); }
			~LoginPage() override { app.accounts.cancel(); }
			void press(Button b) override
			{
				if (b == Button::B) app.go(homeScreen(app));
				else tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void reconnect(bool slept) override { if (slept && !app.accounts.busy()) renew(0); }
			void lid(bool closed) override
			{
				shut = closed;
				if (closed) { login.close(); newAt = 0; }
				else if (!app.accounts.busy()) renew(0);
			}
			bool told(const std::string& s) override
			{
				if (app.accounts.now() && app.accounts.now().token != before) return false;	// signed in: this page is about to go
				problem = s;
				app.refresh();
				return true;
			}
			void tick(int64_t now) override
			{
				const bool seen = login.phoneSeen(), late = login.late();
				login.poll(now);
				if (login.phoneSeen() != seen) { problem.clear(); app.refresh(); }
				if (login.late() != late) { fill(); app.refresh(); }
				if (!hinted && login.isOpen() && now - shownAt >= 30000) { hinted = true; app.top.dirty = true; }
				if (doneAt) { if (now >= doneAt) app.go(homeScreen(app)); return; }
				if (app.accounts.now() && app.accounts.now().token != before) { doneAt = now + 2000; app.refresh(); return; }	// (the phone still gets its last page)
				if (app.accounts.busy()) return;
				if (used) { used = false; renew(now + 1500); }	// it didn't work: the code is used up
				if (auto p = login.take()) { used = true; problem.clear(); app.accounts.signIn(*p); return; }
				if (login.refusal && !newAt) { problem = tr("Lichess didn't allow it ({1}). Scan the new code.", *login.refusal); renew(now + 1500); app.refresh(); }
				if (shut) return;
				// Lichess sends the phone back to the address it was given: on another one, all begins anew. None for a moment isn't another
				const std::string& at = app.address();
				if (login.isOpen() && !newAt && !at.empty() && at != login.address()) renew(0);
				if (!login.isOpen() && !newAt && !login.late()) renew(0);	// (closed with the lid, while something was being asked)
				if (newAt && now >= newAt && !at.empty()) begin(now);
			}
			int waitMs(int64_t) const override { return 50; }
			void drawTop(Panel& p) override;
			void drawBottom(Panel& p) override;

		private:
			void fill()
			{
				tiles.all = {
					{{16, 372, 300, 92}, login.late() ? tr("New code") : tr("Use token.txt"), "", [this] {
						if (login.late()) renew(0);
						else if (!app.accounts.busy() && !doneAt) app.accounts.fromFile();
					}, 20},
					{{324, 372, 300, 92}, tr("Cancel"), "", [this] { app.go(homeScreen(app)); }, 20}};
				tiles.all[0].with(login.late() ? Icon::Again : Icon::Key);
				tiles.all[1].with(Icon::Close);
			}
			void renew(int64_t at) { newAt = std::max<int64_t>(1, at); }
			void begin(int64_t now)
			{
				newAt = 0;
				hinted = false;
				shownAt = now;
				if (!login.open(app.address(), now)) { newAt = now + 2000; return; }
				qr.set(login.url());
				fill();
				app.refresh();
			}

			Tiles tiles;
			Login login;
			const std::string before = app.accounts.now().token;
			std::string problem;
			Qr qr;
			int64_t newAt = 0, shownAt = 0, doneAt = 0;	// newAt: a new code is made then
			bool used = false, hinted = false, shut = false;
		};

		void LoginPage::drawTop(Panel& p)
		{
			auto alone = [&](Icon i, const std::string& s) {
				p.disc(320, 180, 52, fade(theme.accent, 40));
				p.icon(i, 298, 158, 44, theme.accent);
				p.label(16, 254, s, 26, W - 32, theme.ink, true, 0);
			};
			auto line = [&](const std::string& s, int y, int px, SDL_Color c, bool bold = false) { p.label(16, y, s, px, W - 32, c, bold, 0); };
			if (doneAt) { alone(Icon::Check, tr("Signed in as {1}", app.accounts.now().name)); return; }
			if (app.accounts.busy()) { alone(Icon::Key, tr("Signing in")); return; }
			if (!app.online()) { alone(Icon::NoWifi, tr("Waiting for the Wi-Fi")); return; }
			if (login.late()) { alone(Icon::Clock, tr("This code has run out")); return; }
			if (!login.isOpen() || newAt) return;
			int y = qr.draw(p, 16, 330) + 12;
			line(login.url(), y, 20, theme.ink, true);
			y += 36;
			const std::string say = login.phoneSeen() ? tr("The phone is here. Go on there.") : hinted ? tr("Nothing yet. Is the phone on the same Wi-Fi as this handheld?") : tr("Scan this with your phone's camera");
			for (auto& l : p.wrap(say, 18, W - 60, 3)) { line(l, y, 18, login.phoneSeen() ? theme.accent : hinted ? theme.warn : theme.ink); y += 28; }
		}

		void LoginPage::drawBottom(Panel& p)
		{
			drawHead(p, tr("Sign in to Lichess"), tr("B  Back"));
			int y = 70;
			if (!problem.empty() && !doneAt)
			{
				for (auto& l : p.wrap(problem, 17, W - 40, 6)) { p.text(20, y, l, 17, theme.warn); y += 27; }
				y += 10;
			}
			const std::string steps[] = {tr("Connect the phone to the same Wi-Fi and scan the code above."),
				tr("Sign in on Lichess's page and press Authorize. It warns 'Does not use a secure connection': that's because it leads back to this handheld, and is expected."),
				tr("Come back here. The app may play games and solve puzzles for you, and can't see your password or e-mail.")};
			int n = 1;
			for (auto& s : steps)
			{
				const auto lines = p.wrap(s, 17, W - 78, 4);
				if (y + (int)lines.size() * 27 > 366) break;
				p.disc(32, y + 13, 13, theme.accent);
				p.label(19, y + 1, std::to_string(n++), 15, 26, theme.onAccent, true, 0);
				for (auto& l : lines) { p.text(56, y, l, 17, theme.ink); y += 27; }
				y += 8;
			}
			tiles.draw(p);
		}
	}
	std::unique_ptr<Screen> loginScreen(App& a) { return std::make_unique<LoginPage>(a); }
}
