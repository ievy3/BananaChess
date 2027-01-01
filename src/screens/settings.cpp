#include "app.h"
#include "lang.h"
#include "theme.h"
#include "ui/tiles.h"
#include "version.h"

namespace app
{
	namespace
	{
		const char* soundsNow(const std::string& s) { return s == "on" ? tr("On") : s == "quiet" ? tr("Quiet") : s == "off" ? tr("Off") : tr("The handheld's"); }

		class SettingsPage : public Screen
		{
		public:
			explicit SettingsPage(App& a) : Screen(a) { fill(); }
			void press(Button b) override
			{
				if (b == Button::B) { app.go(homeScreen(app)); return; }
				tiles.press(b);
				app.top.dirty = true;
			}
			bool pointer(Pointer::Kind k, int x, int y) override
			{
				if (!tiles.pointer(k, x, y)) return false;
				app.top.dirty = true;
				return true;
			}
			// what the chosen one is for
			void drawTop(Panel& p) override
			{
				static const char* const WHAT[] = {
					N_("With your Lichess account you play people and the computer, and puzzles count for your rating. The app can do nothing else with it."),
					N_("The language of the app. Until you choose one it's the handheld's."),
					N_("Dark for the evening, light for the day."),
					N_("Games, puzzles and Lichess TV all have this board and these pieces."),
					N_("Ticks in the menus, the knock of the pieces, and chimes in games and puzzles."),
					N_("Moves count only once you have pressed Yes. Good for whoever taps the wrong square now and then."),
					N_("New versions, who made the app and what it's made with."),
					N_("Tap a pawn 100 times and see how often you hit it."),
					N_("To the first page.")};
				drawHead(p, tr("Settings"), app.online() ? "" : tr("No Wi-Fi"));
				const int i = std::min(tiles.chosen, (int)(sizeof WHAT / sizeof *WHAT) - 1);
				drawCard(p, 60, 84, 520, 320);
				p.disc(320, 168, 58, fade(theme.accent, 36));
				p.icon(tiles.all[i].icon, 298, 146, 44, theme.accent);
				p.label(80, 242, tiles.all[i].title, 25, 480, theme.ink, true, 0);
				int y = 290;
				for (auto& l : p.wrap(tr(WHAT[i]), 17, 440, 4)) { p.label(100, y, l, 17, 440, theme.dim, false, 0); y += 26; }
				p.label(20, 440, std::string(APP) + "  v" + VERSION, 14, W - 40, theme.dim, false, 0);
			}
			void drawBottom(Panel& p) override
			{
				fill();	// (the account may have come or gone)
				drawHead(p, tr("Settings"), tr("B  Back"));
				tiles.draw(p);
			}

		private:
			void fill()
			{
				std::string language = tr("The handheld's");
				for (auto& l : uiLanguages())
					if (l.code == app.store.set.text) language = l.name;
				const auto update = app.updater.state();
				tiles.all = {
					{{16, 64, 608, 78}, tr("Lichess account"), app.accounts.leaving() ? std::string(tr("Signing out")) : app.accounts.busy() ? std::string(tr("Signing in")) : app.accounts.now() ? app.accounts.now().name : std::string(tr("Not signed in")), [this] {
						if (app.accounts.busy()) app.toast(tr("Just a moment"));
						else app.go(app.accounts.now() ? accountScreen(app) : loginScreen(app));
					}, 19},
					{{16, 150, 300, 78}, tr("Language"), language, [this] { app.go(languageScreen(app)); }, 19},
					{{324, 150, 300, 78}, tr("Colors"), app.store.set.light ? tr("Light") : tr("Dark"), [this] {
						app.store.set.light = !app.store.set.light;
						app.store.save();
						setTheme(app.store.set.light);
						fill();
						app.refresh();
					}, 19},
					{{16, 236, 300, 78}, tr("Board and pieces"), std::string(tr(BOARDS[app.store.set.board].name)) + " · " + tr(PIECES_NAMES[app.store.set.pieces]), [this] { app.go(boardScreen(app)); }, 19},
					{{324, 236, 300, 78}, tr("Sounds"), soundsNow(app.store.set.sounds), [this] {
						auto& s = app.store.set.sounds;
						s = s.empty() ? "on" : s == "on" ? "quiet" : s == "quiet" ? "off" : "";
						app.store.save();
						app.sounds.level(s);	// (the press itself lets it be heard)
						fill();
					}, 19},
					{{16, 322, 300, 78}, tr("Ask before each move"), "", [this] {
						app.store.set.confirm = !app.store.set.confirm;
						app.store.save();
						fill();
					}, 18},
					{{324, 322, 300, 78}, tr("About and updates"), update == Updater::Found ? tr("{1} is out", app.updater.release.version) : update == Updater::Ready ? std::string(tr("Restart to update")) : std::string("v") + VERSION, [this] { app.go(aboutScreen(app)); }, 19},
					{{16, 408, 300, 60}, tr("Touch check"), "", [this] { app.go(aimScreen(app)); }, 19},
					{{324, 408, 300, 60}, tr("Back"), "", [this] { app.go(homeScreen(app)); }, 19}};
				const Icon icons[] = {Icon::User, Icon::Globe, app.store.set.light ? Icon::Sun : Icon::Moon, Icon::Board, app.store.set.sounds == "off" ? Icon::Mute : Icon::Sound, Icon::Ask, Icon::Info, Icon::Touch, Icon::Home};
				for (int i = 0; i < 9; i++) tiles.all[i].icon = icons[i];
				tiles.all[5].toggle = app.store.set.confirm;
				tiles.all[6].on = update == Updater::Found || update == Updater::Ready;
			}
			Tiles tiles;
		};

		// the handheld's own, then each there is
		class LanguagePage : public Screen
		{
		public:
			explicit LanguagePage(App& a) : Screen(a) { fill(); }
			void press(Button b) override
			{
				if (b == Button::B) app.go(settingsScreen(app));
				else tiles.press(b);
			}
			bool pointer(Pointer::Kind k, int x, int y) override { return tiles.pointer(k, x, y); }
			void drawTop(Panel& p) override
			{
				drawHead(p, tr("Language"), "");
				p.disc(320, 200, 74, fade(theme.accent, 36));
				p.icon(Icon::Globe, 272, 152, 96, theme.accent);
				std::string now = "English";
				const std::string code = app.store.set.text.empty() ? systemLanguage() : app.store.set.text;
				std::vector<std::string> codes;
				for (auto& l : uiLanguages()) codes.push_back(l.code);
				for (auto& l : uiLanguages())
					if (l.code == nearest(code, codes)) now = l.name;
				p.label(20, 300, now, 30, W - 40, theme.ink, true, 0);
			}
			void drawBottom(Panel& p) override
			{
				drawHead(p, tr("Language"), tr("B  Back"));
				tiles.draw(p);
			}

		private:
			void fill()
			{
				const auto& all = uiLanguages();
				const int n = std::min(24, (int)all.size() + 1), across = n > 12 ? 3 : 2, rows = (n + across - 1) / across;
				const int w = (608 - (across - 1) * 8) / across, h = std::min(76, (404 - (rows - 1) * 8) / rows);
				tiles.all.clear();
				for (int i = 0; i < n; i++)
				{
					const std::string code = i ? all[i - 1].code : "";
					const bool on = app.store.set.text == code;
					tiles.all.push_back({{16 + i % across * (w + 8), 66 + i / across * (h + 8), w, h}, i ? all[i - 1].name : std::string(tr("The handheld's")), "", [this, code] {
						app.store.set.text = code;
						app.store.save();
						app.speak();
						const int at = tiles.chosen;
						fill();
						tiles.chosen = at;
						app.refresh();
					}, 18, on});
					if (on) tiles.chosen = i;
				}
			}
			Tiles tiles;
		};
	}
	std::unique_ptr<Screen> settingsScreen(App& a) { return std::make_unique<SettingsPage>(a); }
	std::unique_ptr<Screen> languageScreen(App& a) { return std::make_unique<LanguagePage>(a); }
}
