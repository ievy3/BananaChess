#pragma once
#include "net/http.h"
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace app
{
	// One of Lichess's streams, held open on a thread of its own that opens it again by itself. What it says is taken on the
	// main thread with take(); onNews runs on the stream's thread: push an event, nothing more.
	class Stream
	{
	public:
		struct Openings
		{
			static constexpr int MOST = 20, WITHIN = 600000;
			std::mutex m;
			std::deque<int64_t> times;
			int64_t next(int64_t now);	// 0: it's all right (and counted), otherwise when it will be
			void undo();	// the last one never got anywhere
		};
		struct Rule
		{
			std::string name;	// for the log
			int idleMs = 0;	// how long nothing at all may come (Http::stream)
			std::vector<int> again;	// ms before it's opened again, one after another
			// for the account's events, which Lichess lets one open 30 times in 10 minutes, and once at a time
			std::shared_ptr<Openings> openings;	// kept by whoever starts it: 20 in 10 minutes, whoever counts them
			int pauseMs = 0;	// after a 429, longer than all other requests rest
			bool once = false;	// not opened again: Ended, or Refused whatever the status
			bool alone = false;	// closed again and again as soon as it's open: somebody else opens it too. Refused, status 0
		};
		struct Line
		{
			std::string text;
			int64_t at = 0;	// bootMs() as it came
			bool first = false;	// the first one of a connection: what was known before is old
			int connection = 0;	// which one, from 1
		};
		struct State
		{
			enum Phase { Off, Opening, Open, Waiting, Refused, Ended } phase = Off;	// Refused: it doesn't try again by itself
			int64_t until = 0;	// Waiting: when it tries again (bootMs)
			long status = 0;	// Refused: the answer's
			std::string why;	// Refused: the server's words. Waiting: what went wrong
			bool clock = false;	// Waiting: only for the handheld's clock to be set
			bool busy = false;	// Waiting: Lichess asked for a pause (429)
			int connection = 0;	// Open: which one
			bool clean = false;	// Ended: by the server
		};

		// eager: after a sleep or a lost Wi-Fi, every second for a while
		void start(const Request& r, const Rule& rule, std::function<void()> onNews, bool eager = false);
		void stop();	// doesn't wait for it
		~Stream() { stop(); }
		std::vector<Line> take();
		State state() const;
		static int running();	// threads still winding down

	private:
		struct Session;
		std::shared_ptr<Session> s;
	};

	// What an error says: Lichess's "error" is a text in some answers and an object of lists in others.
	std::string apiError(const std::string& body);
	// Every request to Lichess rests after a 429, whichever got it. 0: go on, otherwise till when (bootMs)
	int64_t restUntil();
	void rest(int ms);
}
