#pragma once
#include "gfx.h"
#include "input.h"
#include "net/http.h"
#include "touch.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace app
{
	class App;

	// What's on both panels at a time. All of it on the main thread; times are bootMs().
	class Screen
	{
	public:
		explicit Screen(App& a) : app(a) {}
		virtual ~Screen() = default;	// (what it has open is closed with it)
		virtual void press(Button) {}	// a press, or a held direction again
		virtual bool pointer(Pointer::Kind, int, int) { return false; }	// the bottom panel, in units; true: it looks different now
		virtual void news() {}	// a stream has something
		virtual void reconnect(bool) {}	// after a sleep (true), or the Wi-Fi is back or another one: every connection is dead
		virtual void lid(bool) {}	// closed, open
		virtual bool told(const std::string&) { return false; }	// something about the account; true: it's shown here, no toast needed
		virtual void tick(int64_t) {}
		// about games on Lichess
		virtual bool events() const { return false; }	// the account's games are to be heard of
		virtual bool welcomes() const { return false; }	// one with a clock may take this screen's place by itself
		virtual bool playing() const { return false; }	// requests are for the game alone
		virtual bool clockRuns() const { return false; }	// quitting isn't to happen by accident
		virtual int waitMs(int64_t) const { return 1000; }	// how long nothing will change by itself
		virtual void drawTop(Panel&) = 0;
		virtual void drawBottom(Panel&) = 0;

	protected:
		// an answer that comes when this screen is gone is dropped
		std::function<void(const HttpResult&)> mine(std::function<void(const HttpResult&)> f) const
		{
			return [w = std::weak_ptr<char>(here), f = std::move(f)](const HttpResult& r) { if (w.lock()) f(r); };
		}
		App& app;

	private:
		const std::shared_ptr<char> here = std::make_shared<char>();
	};

	std::unique_ptr<Screen> homeScreen(App& a);
	std::unique_ptr<Screen> tvScreen(App& a);
	std::unique_ptr<Screen> settingsScreen(App& a);
	std::unique_ptr<Screen> languageScreen(App& a);
	std::unique_ptr<Screen> boardScreen(App& a);
	std::unique_ptr<Screen> aboutScreen(App& a);
	std::unique_ptr<Screen> loginScreen(App& a);
	std::unique_ptr<Screen> accountScreen(App& a);
	std::unique_ptr<Screen> localScreen(App& a);
	std::unique_ptr<Screen> puzzlesScreen(App& a);
	std::unique_ptr<Screen> puzzleScreen(App& a, bool today);	// today's, or one after another as it's set
	std::unique_ptr<Screen> aimScreen(App& a);
	std::unique_ptr<Screen> aiScreen(App& a, bool start = false);	// start: right away, as it was set last
	std::unique_ptr<Screen> seekScreen(App& a, bool start = false);	// the same, against somebody
	std::unique_ptr<Screen> gamesScreen(App& a);
	std::unique_ptr<Screen> onlineScreen(App& a, const std::string& game);	// (through App::enter)
}
