#pragma once
#include "account.h"
#include "clock.h"
#include "gfx.h"
#include "jobs.h"
#include "lichess/games.h"
#include "lichess/seek.h"
#include "lichess/stream.h"
#include "screen.h"
#include "solves.h"
#include "sound.h"
#include "store.h"
#include "ui/pieces.h"
#include "updater.h"
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>

namespace app
{
	// What the screens share: the panels, the settings, the Wi-Fi's state, a short message over everything, and the way from
	// one screen to the next.
	std::string ratingsText(const Ratings& r);	// "Rapid 1500?, classical -"
	std::string rivalText(const Playing& g);	// "Level 3", "somebody 1500"
	extern const Wish SEEK_TIMES[4];	// what one can look for
	struct PuzzleKind { const char *key, *name, *about = nullptr; };	// as Lichess writes it, and in words
	constexpr int PUZZLE_THEME_COUNT = 12, PUZZLE_LEVEL_COUNT = 5;
	extern const PuzzleKind PUZZLE_THEMES[PUZZLE_THEME_COUNT], PUZZLE_LEVELS[PUZZLE_LEVEL_COUNT];
	std::string puzzleRatingText(const Ratings& r);	// "1512?", or a dash
	std::string untilText(int days);	// till the sign-in ends

	class App
	{
	public:
		App(Panel& top, Panel& bottom, const Pieces& topPieces, const Pieces& bottomPieces, Uint32 evStream, Uint32 evDone);
		void start(const std::string& stateDir);
		void end();	// closes the screen and what it has open
		void press(Button b, bool down);
		void pointer(Pointer::Kind kind, float x, float y);	// 0..1 across the bottom panel
		void lid(bool closed);
		void woke();
		void done(const Jobs::Done& d) { if (d) d(); settle(); }	// a job's answer
		void news();
		void askQuit();	// F + Start: asked twice while a clock runs
		void tick();
		int waitMs() const;	// how long nothing will happen by itself
		void draw();	// the panels that changed
		bool quit = false, restart = false;	// restart: quit, and begin again with the update

		// for the screens
		void go(std::unique_ptr<Screen> s) { next = std::move(s); }	// once what's under way is done
		void toast(const std::string& s, int ms = 2500);
		void sound(Sounds::Kind k) { heard = std::max(heard, k); }	// (one at a time: the one that matters most)
		Sounds sounds;
		Updater updater;
		void refresh() { top.dirty = bottom.dirty = true; }
		std::function<void()> streamNews() const;	// what a stream calls when it has something
		void speak();	// the app's language, as it's set
		bool online() const { return !wifi.empty(); }
		const std::string& address() const { return wifi; }	// "": none
		Panel &top, &bottom;
		const Pieces &topPieces, &bottomPieces;
		Store store;
		Accounts accounts;
		Solves solves;
		std::string solvesToken;	// what the results on their way were sent with
		// Lichess, as the account that's signed in
		Request request(const std::string& method, const std::string& path) const;
		void lichess(const std::string& method, const std::string& path, const std::string& body, std::function<void(const HttpResult&)> then);	// (then: through Screen::mine)
		void fetch(const std::string& path, std::function<void(const HttpResult&)> then);	// what anyone may ask for: nothing of the account's goes along
		int64_t mayStart(int64_t now) const;	// 0: another game may be begun, otherwise when: Lichess allows five in a minute
		void started() { starts.push_back(bootMs()); }
		void enter(const std::string& game);
		Games games;
		// somebody to play against. The game that comes of it takes any screen's place, even a while after it was called off:
		// whoever doesn't make the first move is barred for a time
		void seek(const Wish& w) { seeker.begin(w, bootMs()); pursue(); }
		void seekCancel() { seeker.cancel(bootMs()); pursue(); }
		Seeker seeker;
		std::optional<int> change(const std::string& game) const { const auto i = changes.find(game); return i == changes.end() ? std::nullopt : i->second; }	// of the rating
		int homeChosen = -1;	// what was chosen there last; -1: nothing yet

	private:
		void lookAtWifi();
		void settle();	// goes to the next screen, if there is one
		void hear(bool anew = false, bool eager = false);	// the account's events: open where a screen wants them
		void arrive();	// a game with a clock that's going on is gone to by itself, once
		const std::shared_ptr<std::atomic<int>> underway = std::make_shared<std::atomic<int>>(0);	// lichess() requests without an answer yet
		void freshLines();	// the connection kept for short requests is dead
		void pursue();	// does what the seeker wants, and goes to the game it has found
		Uint32 evStream, evDone;
		Stream events, hunt;	// hunt: open while Lichess looks for an opponent
		bool hunting = false;
		std::map<std::string, std::optional<int>> changes;	// of the games that ended meanwhile
		const std::shared_ptr<Stream::Openings> openings = std::make_shared<Stream::Openings>();
		std::string heardFor;	// the token the events are for
		int64_t idleSince = 0, hearAt = 0;	// no screen has wanted them since; not before then
		bool hearing = false;
		int64_t quietTill = 0;	// a game has taken the screen's place: what's pressed was meant for the one before
		std::set<std::string> entered;
		std::deque<int64_t> starts;
		int64_t quitAsked = 0;
		Jobs api;	// one worker: Lichess wants one request at a time
		Jobs aside;	// for the app's own updates
		Sounds::Kind heard = Sounds::None;
		void play();	// what sound() was told
		bool backDown = false;	// a finger came down on the way back
		struct { int n = 0, most = 0; int64_t all = 0; } drawn;	// how long drawing takes, for the log
		int64_t turnedAt = 0;	// when this screen took the last one's place
		std::unique_ptr<Screen> screen, next;
		Button held = Button::None;
		int64_t heldAt = 0, repeatAt = 0, wifiAt = 0, toastUntil = 0, toastAt = 0;
		std::string toastText, wifi, lastWifi;	// lastWifi: the one before it went away
		bool shut = false, deaf = false;	// deaf: the finger on the panel came down on another screen
	};
}
