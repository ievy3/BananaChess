// The account the handheld is signed in to, and the way out of it.
#include "app.h"
#include "lang.h"
#include "theme.h"
#include "ui/tiles.h"
#include <ctime>

namespace app
{
	std::string ratingsText(const Ratings& r)
	{
		auto one = [](int n, bool guess) { return n ? std::to_string(n) + (guess ? "?" : "") : std::string("-"); };
		return tr("Rapid {1}, classical {2}", one(r.rapid, r.rapidGuess), one(r.classical, r.classicalGuess));
	}

	std::string puzzleRatingText(const Ratings& r) { return r.puzzle ? std::to_string(r.puzzle) + (r.puzzleGuess ? "?" : "") : "\u2013"; }

	std::string untilText(int days) { return days ? tr("Sign in again within {1} days", std::to_string(days)) : std::string(tr("The sign-in ends today")); }

	namespace
	{
		class AccountPage : public Screen
		{
		public:
			explicit AccountPage(App& a) : Screen(a) { fill(); }
			void press(Button b) override
			{
				if (b == Button::B) { if (!app.accounts.busy()) app.go(settingsScreen(app)); }
				else tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void tick(int64_t) override { if (!app.accounts.now()) app.go(settingsScreen(app)); }
			void drawTop(Panel& p) override
			{
				drawHead(p, tr("Lichess account"), "");
				drawCard(p, 100, 84, 440, 320);
				p.disc(320, 148, 42, theme.accent);
				p.icon(Icon::User, 298, 126, 44, theme.onAccent);
				p.label(120, 208, app.accounts.now().name, 28, 400, theme.ink, true, 0);
				p.label(120, 264, ratingsText(app.accounts.ratings()), 18, 400, theme.dim, false, 0);
				p.label(120, 296, tr("Your puzzle rating: {1}", puzzleRatingText(app.accounts.ratings())), 18, 400, theme.dim, false, 0);
				if (const int days = daysLeft(app.accounts.now(), time(nullptr)); days >= 0)
					p.label(120, 328, untilText(days), 17, 400, days <= 14 ? theme.warn : theme.dim, false, 0);
			}
			void drawBottom(Panel& p) override
			{
				drawHead(p, tr("Lichess account"), tr("B  Back"));
				int y = 76;
				for (auto& s : {tr("Whoever has this card can play games with this account. Sign out before you lend or sell it."),
					tr("Removing the app doesn't sign you out.")})
				{
					p.icon(Icon::Info, 20, y, 26, theme.accent);
					for (auto& l : p.wrap(s, 17, W - 84, 5)) { p.text(58, y, l, 17, theme.ink); y += 27; }
					y += 8;
				}
				tiles.draw(p);
			}

		private:
			void fill()
			{
				const char* const say = app.accounts.leaving() ? tr("Signing out") : sure ? tr("Press again to sign out") : tr("Sign out");
				tiles.all = {
					{{16, 260, 300, 92}, say, "", [this] {
						if (app.accounts.busy()) return;
						if (!sure) sure = true;
						else app.accounts.signOut();
						fill();
						app.refresh();
					}, 19},
					{{324, 260, 300, 92}, tr("Sign in again"), "", [this] { if (!app.accounts.busy()) app.go(loginScreen(app)); }, 19},
					{{16, 372, 608, 92}, tr("Back"), "", [this] { if (!app.accounts.busy()) app.go(settingsScreen(app)); }, 21}};
				tiles.all[0].with(sure ? Icon::Check : Icon::Exit);
				tiles.all[1].with(Icon::Again);
				tiles.all[2].with(Icon::Left);
				if (tiles.chosen < 0 || first) { tiles.chosen = 2; first = false; }
			}
			Tiles tiles;
			bool sure = false, first = true;
		};
	}
	std::unique_ptr<Screen> accountScreen(App& a) { return std::make_unique<AccountPage>(a); }
}
