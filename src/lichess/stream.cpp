#include "lichess/stream.h"
#include "applog.h"
#include "clock.h"
#include "json.h"
#include "lichess/backoff.h"
#include "net/address.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

namespace app
{
	static std::atomic<int> alive{0};
	int Stream::running() { return alive.load(); }

	static std::atomic<int64_t> resting{0};
	int64_t restUntil() { const int64_t t = resting; return t > bootMs() ? t : 0; }
	void rest(int ms)
	{
		const int64_t to = bootMs() + ms;
		int64_t was = resting;
		while (was < to && !resting.compare_exchange_weak(was, to)) {}
	}

	std::string apiError(const std::string& body)
	{
		bool ok = false;
		const Json j = Json::parse(body, &ok);
		if (!ok) return "";
		const Json& e = j["error"];
		if (e.type == Json::String) return e.string;
		std::string all;
		// {"error":{"time":["Invalid clock"]}}
		for (auto& f : e.fields)
			for (auto& i : f.second.type == Json::Array ? f.second.items : std::vector<Json>{f.second})
				if (i.type == Json::String) all += (all.empty() ? "" : " ") + i.string;
		return all;
	}

	int64_t Stream::Openings::next(int64_t now)
	{
		std::lock_guard<std::mutex> g(m);
		while (!times.empty() && now - times.front() >= WITHIN) times.pop_front();
		if (times.size() >= MOST) return times.front() + WITHIN;
		times.push_back(now);
		return 0;
	}

	void Stream::Openings::undo()
	{
		std::lock_guard<std::mutex> g(m);
		if (!times.empty()) times.pop_back();
	}

	struct Stream::Session
	{
		Request request;
		Rule rule;
		std::function<void()> onNews;
		Backoff backoff;
		std::atomic<bool> quit{false};
		std::mutex m;
		std::vector<Line> news;	// (the main thread takes them many times a second: no limit, nothing lost)
		State state;

		void say(State now)
		{
			{
				std::lock_guard<std::mutex> g(m);
				state = std::move(now);
			}
			if (!quit) onNews();
		}
		void waitTill(int64_t until, const std::string& why, bool clock, bool busy)
		{
			State w;
			w.phase = State::Waiting;
			w.until = until;
			w.why = why;
			w.clock = clock;
			w.busy = busy;
			say(w);
			while (!quit && bootMs() < until && !(busy && restUntil() > until)) std::this_thread::sleep_for(std::chrono::milliseconds(50));
		}

		void run()
		{
			const char* name = rule.name.c_str();
			const int64_t born = bootMs();
			int64_t lostAt = 0;	// when the last connection ended
			int brief = 0;	// connections in a row that the server closed at once
			for (int turn = 1; !quit; turn++)
			{
				// (another request may be refused meanwhile, which makes the pause longer)
				while (const int64_t r = quit ? 0 : restUntil()) waitTill(r, "", false, true);
				if (quit) break;
				if (rule.openings)
					while (const int64_t t = quit ? 0 : rule.openings->next(bootMs())) waitTill(t, "", false, true);
				if (quit) break;
				State now;
				now.phase = State::Opening;
				say(now);
				int64_t openAt = 0, heard = 0, longest = 0, reportAt = 0;
				long lines = 0;
				bool first = true;
				auto opened = [&] {
					openAt = heard = bootMs();
					reportAt = openAt + 600000;
					logf("%s: open, connection %d, %.1f s after %s", name, turn, (openAt - (lostAt ? lostAt : born)) / 1000.0, lostAt ? "the last one ended" : "it was asked for");
					State s;
					s.phase = State::Open;
					s.connection = turn;
					say(s);
				};
				auto line = [&](std::string_view text) {
					const int64_t t = bootMs();
					longest = std::max(longest, t - heard);
					heard = t;
					lines++;
					if (t > reportAt)
					{
						logf("%s: open for %lld s, %ld lines, the longest gap %.1f s", name, (long long)(t - openAt) / 1000, lines, longest / 1000.0);
						reportAt = t + 600000;
					}
					{
						std::lock_guard<std::mutex> g(m);
						news.push_back({std::string(text), t, first, turn});
					}
					first = false;
					if (!quit) onNews();
				};
				StreamResult r;
				{
					// (a new one each time: its addresses are looked up again, on another Wi-Fi too)
					Http http(&quit);
					r = http.stream(request, rule.idleMs, opened, line);
				}
				if (rule.openings && !openAt && !r.reached) rule.openings->undo();
				const int64_t t = bootMs();
				static const char* const ENDS[] = {"the server closed it", "stopped", "it went quiet", "refused", "lost"};
				if (openAt) logf("%s: %s after %lld s, %ld lines, the longest gap %.1f s%s%s", name, ENDS[r.end], (long long)(t - openAt) / 1000, lines,
					std::max(longest, t - heard) / 1000.0, r.error.empty() ? "" : ": ", r.error.c_str());
				else if (r.end != StreamResult::Stopped) logf("%s: not opened: %ld %s", name, r.status, r.error.c_str());
				if (quit) break;
				if (openAt || !lostAt) lostAt = t;

				if (r.end == StreamResult::Refused && r.status == 429) rest(60000);
				if (rule.once && r.end != StreamResult::Refused)
				{
					State s;
					s.phase = State::Ended;
					s.clean = r.end == StreamResult::Closed;
					s.why = r.error;
					say(s);
					break;
				}
				if (r.end == StreamResult::Refused && r.status == 429 && !rule.once)
				{
					if (rule.pauseMs) waitTill(t + rule.pauseMs, "", false, true);
					continue;
				}
				brief = r.end == StreamResult::Closed && openAt && t - openAt < 10000 ? brief + 1 : 0;
				if (rule.alone && brief >= 3) { State s; s.phase = State::Refused; say(s); break; }
				if (r.end == StreamResult::Refused && (r.status < 500 || rule.once))
				{
					State s;
					s.phase = State::Refused;
					s.status = r.status;
					s.why = apiError(r.body);
					say(s);
					break;
				}
				if (r.certificate && clockWaiting()) { waitTill(t + 5000, "", true, false); continue; }
				waitTill(t + backoff.next(t, openAt ? t - openAt : 0), r.end == StreamResult::Refused ? std::to_string(r.status) : r.error, false, false);
			}
		}
	};

	void Stream::start(const Request& r, const Rule& rule, std::function<void()> onNews, bool eager)
	{
		stop();
		s = std::make_shared<Session>();
		s->request = r;
		s->rule = rule;
		s->onNews = std::move(onNews);
		s->backoff.steps = rule.again;
		if (eager) s->backoff.eagerUntil = bootMs() + 15000;
		s->state.phase = State::Opening;
		alive++;
		std::thread([p = s] { p->run(); alive--; }).detach();
	}

	void Stream::stop()
	{
		if (s) s->quit = true;	// (its thread sees it within a second and lets go of the session)
		s.reset();
	}

	std::vector<Stream::Line> Stream::take()
	{
		std::vector<Line> out;
		if (!s) return out;
		std::lock_guard<std::mutex> g(s->m);
		out.swap(s->news);
		return out;
	}

	Stream::State Stream::state() const
	{
		if (!s) return {};
		std::lock_guard<std::mutex> g(s->m);
		return s->state;
	}
}
