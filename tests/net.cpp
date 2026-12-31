// Http and Stream against tests/mock_lichess.py: make test (tests/run_net.py starts both). Each part is a run of its own, so
// that they can go on at the same time: they mostly wait.
#include "check.h"
#include "clock.h"
#include "json.h"
#include "lichess/stream.h"
#include "net/http.h"
#include "sha256.h"
#include "update.h"
#include <chrono>
#include <cstring>
#include <thread>
#include <unistd.h>

using namespace app;

static std::string tv(const char* channel) { return server("https://lichess.org") + "/api/tv/" + channel + "/feed"; }
static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

struct Got { StreamResult r; int opened = 0, lines = 0; int64_t took = 0; };
static Got stream(const char* channel, int idle, int header = 3000, std::atomic<bool>* quit = nullptr)
{
	Got g;
	Http h(quit);
	Request q;
	q.url = tv(channel);
	q.timeoutMs = header;
	const int64_t t = bootMs();
	g.r = h.stream(q, idle, [&] { g.opened++; }, [&](std::string_view) { g.lines++; });
	g.took = bootMs() - t;
	return g;
}

static void requests()
{
	Http h;
	Request q;
	const std::string at = server("https://lichess.org");
	q.url = at + "/x"; q.method = "POST"; q.body = "a=1&b=2"; q.headers = {"Content-Type: application/x-www-form-urlencoded"};
	HttpResult r = h.send(q);
	Json j = Json::parse(r.body);
	CHECK(r.ok() && j["method"].str() == "POST" && j["body"].str() == "a=1&b=2" && j["agent"].str().find('/') != std::string::npos);
	CHECK(j["agent"].str().find("user:") == std::string::npos && j["agent"].str().find("as:") == std::string::npos);
	q.method = "DELETE"; q.body.clear(); q.headers = {"Authorization: Bearer abc"};
	r = h.send(q);
	j = Json::parse(r.body);
	CHECK(r.ok() && j["method"].str() == "DELETE" && j["auth"].str() == "Bearer abc");
	q = {}; q.url = at + "/count";
	CHECK(h.send(q).ok());	// (nothing of the DELETE is left on the handle)
	q.url = at + "/nothing";
	r = h.send(q);
	CHECK(r.status == 404 && apiError(r.body) == "Not found");
	q.url = tv("moved");
	CHECK(h.send(q).status == 303);
	q.url = at + "/slow/answer"; q.timeoutMs = 1000;
	const int64_t t = bootMs();
	r = h.send(q);
	CHECK(r.status == 0 && !r.error.empty() && bootMs() - t < 2000);
}

static void ends()
{
	Got g = stream("drop", 0);
	CHECK(g.r.end == StreamResult::Closed && g.r.status == 200 && g.opened == 1 && g.lines == 4);
	g = stream("cut", 0);
	CHECK(g.r.end == StreamResult::Network && g.opened == 1 && g.lines == 4 && !g.r.error.empty());
	for (int code : {400, 401, 403, 404, 429, 500})
	{
		g = stream(std::to_string(code).c_str(), 0);
		CHECK(g.r.end == StreamResult::Refused && g.r.status == code && !g.opened && !g.lines && apiError(g.r.body) == "this is a " + std::to_string(code));
	}
	g = stream("moved", 0);
	CHECK(g.r.end == StreamResult::Refused && g.r.status == 303 && g.r.body.empty() && !g.opened);
	g = stream("empty", 0);
	CHECK(g.r.end == StreamResult::Closed && g.r.status == 200 && g.opened == 1 && !g.lines);
	g = stream("endless", 0);
	CHECK(g.r.end == StreamResult::Network && !g.lines && g.r.error == "a line without an end");
}

static void quiet()
{
	Got g = stream("quiet", 3000);
	CHECK(g.r.end == StreamResult::Idle && g.lines == 1 && g.took >= 3000 && g.took < 6000);
	// blank lines say it's alive; then stopped from another thread, seen within a second or so
	std::atomic<bool> quit{false};
	int64_t told = 0;
	std::thread t([&] { nap(7000); told = bootMs(); quit = true; });
	g = stream("blank", 3000, 3000, &quit);
	const int64_t after = bootMs();
	t.join();
	CHECK(g.r.end == StreamResult::Stopped && g.lines == 1 && after - told < 1500);
}

static void silent()
{
	Got g = stream("mute", 0);
	CHECK(g.r.end == StreamResult::Network && g.r.error == "no answer" && !g.opened && g.took >= 3000 && g.took < 5000);
	// without a limit a quiet stream stays: TV has no blank lines
	std::atomic<bool> quit{false};
	std::thread t([&] { nap(6000); quit = true; });
	g = stream("quiet", 0, 3000, &quit);
	t.join();
	CHECK(g.r.end == StreamResult::Stopped && g.lines == 1 && g.took >= 6000 && g.took < 7600);
}

static Stream::State::Phase waitFor(Stream& s, Stream::State::Phase p, int ms)
{
	for (const int64_t to = bootMs() + ms; bootMs() < to && s.state().phase != p;) nap(10);
	return s.state().phase;
}

static void again()
{
	using S = Stream::State;
	Stream s;
	std::atomic<int> news{0};
	Request q;
	q.url = tv("drop");
	q.timeoutMs = 3000;
	Stream::Rule rule;
	rule.name = "test";
	rule.again = {300, 900, 900};
	s.start(q, rule, [&] { news++; });
	CHECK(waitFor(s, S::Open, 2000) == S::Open);
	CHECK(waitFor(s, S::Waiting, 2000) == S::Waiting && s.state().until > bootMs());
	auto got = s.take();
	CHECK(got.size() == 4 && got[0].first && !got[1].first && got[0].at <= got[3].at && news >= 6);
	CHECK(waitFor(s, S::Open, 2000) == S::Open);
	nap(300);
	got = s.take();
	CHECK(!got.empty() && got[0].first);
	s.stop();
	CHECK(s.take().empty() && s.state().phase == S::Off);
	// an old session's end can't be heard in the new one, and all threads end
	for (int i = 0; i < 5; i++) s.start(q, rule, [&] { news++; });
	CHECK(waitFor(s, S::Open, 2000) == S::Open);
	s.stop();
	for (int i = 0; i < 300 && Stream::running(); i++) nap(10);
	CHECK(Stream::running() == 0);
	const int then = news;
	nap(300);
	CHECK(news == then);
}

static void refused()
{
	using S = Stream::State;
	Stream s, t;
	Request q;
	q.url = tv("404");
	Stream::Rule rule;
	rule.name = "test";
	rule.again = {200};
	s.start(q, rule, [] {});
	CHECK(waitFor(s, S::Refused, 2000) == S::Refused && s.state().status == 404 && s.state().why == "this is a 404");
	q.url = tv("500");
	s.start(q, rule, [] {});
	CHECK(waitFor(s, S::Waiting, 2000) == S::Waiting && s.state().why == "500" && !s.state().busy);
	// nobody asks anything for a while after a 429
	CHECK(!restUntil());
	q.url = tv("429");
	s.start(q, rule, [] {});
	CHECK(waitFor(s, S::Waiting, 2000) == S::Waiting);
	nap(100);
	CHECK(s.state().busy && s.state().until > bootMs() + 58000 && restUntil() > bootMs() + 58000);
	q.url = tv("best");
	t.start(q, rule, [] {});
	CHECK(waitFor(t, S::Waiting, 1000) == S::Waiting && t.state().busy);
	// refused again elsewhere: the ones that wait already wait longer
	rest(120000);
	nap(200);
	CHECK(s.state().phase == S::Waiting && s.state().until > bootMs() + 118000 && t.state().until == s.state().until);
	rest(1000);
	CHECK(restUntil() > bootMs() + 118000);
	s.stop(); t.stop();
	for (int i = 0; i < 300 && Stream::running(); i++) nap(10);
	CHECK(Stream::running() == 0);
}

// an update's download rests while a game goes on, and is gone on with from where it was
static void held()
{
	char folder[] = "/tmp/heldXXXXXX";
	CHECK(mkdtemp(folder));
	Release r;
	r.version = "9.9.9";
	r.url = server("https://lichess.org") + "/drip";
	Sha256 sum;
	for (int i = 0; i < 28572; i++) sum.add("banana ", 7);
	for (const unsigned char c : sum.raw()) { char b[3]; snprintf(b, 3, "%02x", c); r.sha256 += b; }
	r.size = 28572 * 7;
	std::atomic<bool> hold{true}, quit{false};
	std::atomic<int> percent{0};
	std::string why;
	Http h(&quit), ask;
	auto drips = [&](const char* k) { Request q; q.url = server("https://lichess.org") + "/drips"; return Json::parse(ask.send(q).body)[k].integer(); };
	std::thread t([&] { why = fetch(h, folder, r, percent, hold); });
	nap(600);
	CHECK(drips("n") == 0);
	hold = false;
	nap(900);
	hold = true;
	nap(400);
	const int then = percent;
	CHECK(then > 5 && then < 95 && drips("n") == 1);
	nap(1500);
	CHECK(percent == then && drips("n") == 1);
	hold = false;
	t.join();
	// all of it, and right: only then it's found not to be a zip
	CHECK(why == "unpack" && percent == 100 && drips("n") == 2 && drips("last") > 0);
	hold = true;
	std::thread u([&] { why = fetch(h, folder, r, percent, hold); });
	nap(300);
	const int64_t was = bootMs();
	quit = true;
	u.join();
	CHECK(!why.empty() && bootMs() - was < 1500 && !updateReady(folder));
	rmdir(folder);
}

int main(int, char** argv)
{
	httpInit();
	const struct { const char* name; void (*f)(); } PARTS[] = {{"requests", requests}, {"ends", ends}, {"quiet", quiet}, {"silent", silent}, {"again", again}, {"refused", refused}, {"held", held}};
	for (auto& p : PARTS)
		if (argv[1] && !strcmp(argv[1], p.name)) p.f();
	printf("%s: %d checks, %d failed\n", argv[1] ? argv[1] : "?", checks, failed);
	return failed > 0 || !checks;
}
