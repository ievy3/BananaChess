// The parts that need no window, no network and no handheld: make test
#include "check.h"
#include "chess/fen.h"
#include "chess/puzzle.h"
#include "chess/rules.h"
#include "game/local.h"
#include "game/session.h"
#include "lichess/games.h"
#include "lichess/seek.h"
#include "ui/board_input.h"
#include "chess/tv_clock.h"
#include "lichess/tv_game.h"
#include "json.h"
#include "lang.h"
#include "lichess/auth.h"
#include "lichess/backoff.h"
#include "lichess/events.h"
#include "lichess/stream.h"
#include "net/httpd.h"
#include "net/lines.h"
#include "clock.h"
#include "solves.h"
#include "store.h"
#include "theme.h"
#include "touch.h"
#include "update.h"
#include "version.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <linux/input.h>
#include <memory>
#include <unistd.h>
#include <vector>
#include <set>

using namespace app;

static void lines()
{
	const std::string all = "{\"a\":1}\n\n\r\n{\"b\":\"\xEA\xB0\x80\"}\r\nlast\n";
	// cut in pieces of every size, in the middle of a letter too
	for (size_t size = 1; size <= all.size(); size++)
	{
		Lines l;
		std::vector<std::string> got;
		for (size_t i = 0; i < all.size(); i += size)
			CHECK(l.feed(all.data() + i, std::min(size, all.size() - i), [&](std::string_view s) { got.emplace_back(s); }));
		CHECK((got == std::vector<std::string>{"{\"a\":1}", "{\"b\":\"\xEA\xB0\x80\"}", "last"}));
	}
	Lines l;
	int n = 0;
	auto count = [&](std::string_view) { n++; };
	const std::string half(Lines::MOST / 2, 'x');
	CHECK(l.feed("no end yet", 10, count) && n == 0);
	CHECK(l.feed("\n", 1, count) && n == 1);
	CHECK(l.feed(half.data(), half.size(), count) && l.feed(half.data(), half.size(), count) && !l.feed("x", 1, count) && n == 1);
}

static void fen()
{
	const auto p = readFen(START_FEN);
	CHECK(p && p->at[squareAt("e1")] == 'K' && p->at[squareAt("a8")] == 'r' && p->at[squareAt("d8")] == 'q' && !p->at[squareAt("e4")] && p->whiteToMove && p->plies == 0);
	const auto q = readFen("r1bqk2r/p3ppbp/2p2np1/3p4/4PP2/2NB3P/PPPB2P1/R2QK2R b KQkq - 0 10");
	CHECK(q && !q->whiteToMove && q->plies == 19 && q->at[squareAt("f4")] == 'P');
	CHECK(readFen("8/8/8/8/8/8/8/K1k5"));
	for (const char* bad : {"", "8/8/8/8/8/8/8", "9/8/8/8/8/8/8/8", "8/8/8/8/8/8/8/8/8", "ppppppppp/8/8/8/8/8/8/8", "7/8/8/8/8/8/8/8", "x7/8/8/8/8/8/8/8", "8/8/8/8/8/8/8/8 x", "8/8/8/8/8/8/8/8 "})
		CHECK(!readFen(bad));
	CHECK(squareAt("a1") == 0 && squareAt("h8") == 63 && squareAt("i1") == -1 && squareAt("a9") == -1 && squareAt("a") == -1);

	auto last = [](const char* after, const char* uci) { const LastMove m = readLastMove(*readFen(after), uci); return std::make_pair(m.from, m.to); };
	auto are = [](const char* a, const char* b) { return std::make_pair(squareAt(a), squareAt(b)); };
	// castling, both ways of writing it
	const char* shortW = "4k3/8/8/8/8/8/8/5RK1 b", *longW = "4k3/8/8/8/8/8/8/2KR4 b", *shortB = "5rk1/8/8/8/8/8/8/4K3 w", *longB = "2kr4/8/8/8/8/8/8/4K3 w";
	CHECK(last(shortW, "e1h1") == are("e1", "g1") && last(shortW, "e1g1") == are("e1", "g1"));
	CHECK(last(longW, "e1a1") == are("e1", "c1") && last(longW, "e1c1") == are("e1", "c1"));
	CHECK(last(shortB, "e8h8") == are("e8", "g8") && last(longB, "e8a8") == are("e8", "c8"));
	// a rook that goes from e1 to h1 is no castling, whatever stands on g1
	CHECK(last("4k3/8/8/8/8/8/8/6KR b", "e1h1") == are("e1", "h1"));
	CHECK(last(START_FEN, "e2e4") == are("e2", "e4") && last("Q3k3/8/8/8/8/8/8/4K3 b", "a7a8q") == are("a7", "a8"));
	for (const char* none : {"", "e4", "Q@e4", "e2e9", "a1a1", "e7e8qq", "0000"}) CHECK(last(START_FEN, none) == std::make_pair(-1, -1));
}

static void tv()
{
	auto e = readTv(R"({"t":"featured","d":{"id":"CYNeXyLv","orientation":"black","players":[{"color":"white","user":{"name":"pixie","title":"BOT","id":"pixie"},"rating":2524,"seconds":917},{"color":"black","ai":7,"seconds":917}],"fen":"r1bqk2r/p3ppbp/2p2np1/3p4/4P3/2NB3P/PPPB1PP1/R2QK2R w KQkq - 0 10"}})");
	CHECK(e && e->kind == TvEvent::Game && e->id == "CYNeXyLv" && e->blackBelow && e->white.name == "pixie" && e->white.title == "BOT" && e->white.rating == 2524 && !e->white.computer);
	CHECK(e && e->black.computer == 7 && e->black.name.empty() && !e->black.rating && e->whiteClock == -1 && e->blackClock == -1);
	e = readTv(R"({"t":"fen","d":{"fen":"4r3/1p6/p5kp/8/3R1B2/8/P5P1/6K1 b - - 0 37","lm":"d1d4","wc":21,"bc":0}})");
	CHECK(e && e->kind == TvEvent::Move && e->last.from == squareAt("d1") && e->last.to == squareAt("d4") && e->whiteClock == 21 && e->blackClock == 0);
	// a game without a clock, and no last move
	e = readTv(R"({"t":"fen","d":{"fen":"8/8/8/8/8/8/8/K1k5 w - - 0 1"}})");
	CHECK(e && e->whiteClock == -1 && e->last.from == -1);
	for (const char* bad : {"", "{", "{}", "[]", "null", R"({"t":"fen"})", R"({"t":"fen","d":{"fen":"nonsense"}})", R"({"t":"other","d":{"fen":"8/8/8/8/8/8/8/8 w"}})", R"({"t":5,"d":7})"}) CHECK(!readTv(bad));
	e = readTv(R"({"t":"fen","d":{"fen":"8/8/8/8/8/8/8/K1k5 w","wc":-5,"bc":"x","lm":7}})");
	CHECK(e && e->whiteClock == -1 && e->blackClock == -1);

	TvClock c = {65, true, 1000};
	CHECK(c.left(1000) == 65 && c.left(1999) == 65 && c.left(2000) == 64 && c.left(900000) == 0 && c.msToNext(1000) == 1000 && c.msToNext(1999) == 1 && c.msToNext(900000) == -1);
	c.runs = false;
	CHECK(c.left(900000) == 65 && c.msToNext(5000) == -1 && TvClock().left(5) == -1);
	CHECK(TvClock::text(0) == "0:00" && TvClock::text(65) == "1:05" && TvClock::text(3600) == "1:00:00" && TvClock::text(-1).empty());
}

static void waits()
{
	Backoff b;
	b.steps = {2000, 5000, 10000, 30000};
	CHECK(b.next(0, 0) == 2000 && b.next(0, 0) == 5000 && b.next(0, 100) == 10000 && b.next(0, 0) == 30000 && b.next(0, 0) == 30000);
	CHECK(b.next(0, 30001) == 2000 && b.next(0, 0) == 5000);
	b = {};
	b.steps = {2000, 5000};
	b.eagerUntil = 15000;
	CHECK(b.next(1000, 0) == 1000 && b.next(14999, 0) == 1000 && b.next(15000, 0) == 2000);
	CHECK(apiError(R"({"error":"No such token"})") == "No such token" && apiError(R"({"error":{"time":["Invalid clock"],"x":"y"}})") == "Invalid clock y" && apiError("<html>").empty() && apiError("{}").empty());
}

static void json()
{
	bool ok = false;
	Json j = Json::parse(R"({"a":[1,-2.5e1,true,null,"x\n\"\u00e9\ud83d\ude00"],"b":{}})", &ok);
	CHECK(ok && j["a"].items.size() == 5 && j["a"].items[1].number == -25 && j["a"].items[4].str() == "x\n\"\xC3\xA9\xF0\x9F\x98\x80" && !j["none"]["deeper"]);
	Json::parse("{\"a\":1} x", &ok);
	CHECK(!ok);
}

static void fingers()
{
	std::string got;
	Fingers f;
	auto out = [&](Pointer::Kind k, int x, int y) { got += std::string(1, "DMUC"[k]) + std::to_string(x) + "," + std::to_string(y) + " "; };
	auto abs = [&](int code, int v) { f.event(EV_ABS, code, v, out); };
	auto syn = [&] { f.event(EV_SYN, SYN_REPORT, 0, out); };
	auto down = [&](int slot, int x, int y) { abs(ABS_MT_SLOT, slot); abs(ABS_MT_TRACKING_ID, 7 + slot); abs(ABS_MT_POSITION_X, x); abs(ABS_MT_POSITION_Y, y); };
	auto up = [&](int slot) { abs(ABS_MT_SLOT, slot); abs(ABS_MT_TRACKING_ID, -1); };
	auto is = [&](const char* s) { const bool ok = got == s; if (!ok) printf("fingers: %s\n", got.c_str()); got.clear(); return ok; };
	down(0, 1, 2); f.event(EV_KEY, BTN_TOUCH, 1, out); abs(ABS_X, 1); syn(); abs(ABS_MT_POSITION_X, 5); syn(); syn(); up(0); f.event(EV_KEY, BTN_TOUCH, 0, out); syn();
	CHECK(is("D1,2 M5,2 U5,2 "));
	// a second finger ends the first one's touch, and nothing counts till both are gone, whichever goes first
	for (int first : {0, 1})
	{
		down(0, 10, 10); syn(); down(1, 20, 20); syn(); abs(ABS_MT_POSITION_X, 25); syn(); up(first); syn(); down(first, 30, 30); syn(); up(first); syn(); up(1 - first); syn();
		CHECK(is("D10,10 C10,10 "));
		down(0, 3, 3); syn(); up(0); syn();
		CHECK(is("D3,3 U3,3 "));
	}
	// both in one report: neither
	down(0, 1, 1); down(1, 2, 2); syn(); up(0); up(1); syn();
	CHECK(is("D1,1 C1,1 "));
	// one leaves as the other comes: two taps
	down(0, 1, 1); syn(); up(0); down(1, 2, 2); syn(); up(1); syn();
	CHECK(is("D1,1 U1,1 D2,2 U2,2 "));
	// down and up within one report
	down(0, 4, 4); up(0); syn();
	CHECK(is("D4,4 U4,4 "));
	// a screen for one finger
	f = Fingers(); f.slots = false;
	f.event(EV_KEY, BTN_TOUCH, 1, out); abs(ABS_X, 4); abs(ABS_Y, 5); syn(); abs(ABS_Y, 6); syn(); f.event(EV_KEY, BTN_TOUCH, 0, out); syn();
	CHECK(is("D4,5 M4,6 U4,6 "));
}

static void solves(const std::string& d);
static void kept()
{
	char dir[] = "/tmp/chess-unit-XXXXXX";
	if (!mkdtemp(dir)) { CHECK(false); return; }
	const std::string d = dir;
	Store a;
	a.load(d);
	solves(d);
	CHECK(a.set.rated && a.set.tv == "best" && a.set.text.empty() && !a.set.light && !a.set.confirm);
	a.set.tv = "rapid"; a.set.text = "ko"; a.set.light = true; a.set.confirm = true; a.set.board = 4; a.set.pieces = 3; a.set.puzzleLevel = 4; a.set.puzzleTheme = 11; a.set.rated = false;
	a.save();
	Store b;
	b.load(d);
	CHECK(b.set.tv == "rapid" && b.set.text == "ko" && b.set.light && b.set.confirm && b.set.board == 4 && b.set.pieces == 3 && b.set.puzzleLevel == 4 && b.set.puzzleTheme == 11 && !b.set.rated);
	std::ofstream(d + "/settings.conf") << "board=6\npieces=4\npuzzle=5,12\n";
	Store c;
	c.load(d);
	CHECK(!c.set.board && !c.set.pieces && c.set.puzzleLevel == 2 && !c.set.puzzleTheme);
	std::ofstream(d + "/xx.tsv") << "\xEF\xBB\xBF#: language = Test\r\nBack\tZur\xC3\xBC" "ck\r\nLevel {1}\t{1}. Stufe\r\n";
	findLanguages(d);
	CHECK(uiLanguages().size() == 2 && uiLanguages()[1].name == "Test" && useLanguage("xx") == "xx");
	CHECK(std::string(tr("Back")) == "Zur\xC3\xBC" "ck" && tr("Level {1}", "3") == "3. Stufe" && std::string(tr("Not there")) == "Not there");
	CHECK(useLanguage("en") == "en" && std::string(tr("Back")) == "Back");
	for (const char* f : {"/settings.conf", "/xx.tsv"}) unlink((d + f).c_str());
	rmdir(dir);
}

// how many ways there are to play so many moves: the known numbers for these positions, by what the board offers
static size_t ways(const Position& p, int depth)
{
	std::set<std::string> all;
	for (int from = 0; from < 64; from++)
		for (auto& t : p.targets(from))
			for (char c : std::string(t.promotion ? "qrbn" : "-"))
			{
				const std::string u = p.uci(from, t.square, c == '-' ? 0 : c);
				CHECK(!u.empty());
				all.insert(u);
			}
	if (depth == 1) return all.size();
	size_t n = 0;
	for (auto& u : all) { Position next = p; if (!next.play(u)) return 0; n += ways(next, depth - 1); }
	return n;
}

static void rules()
{
	const struct { const char* fen; std::vector<size_t> n; } KNOWN[] = {{"startpos", {20, 400, 8902}},
		{"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", {48, 2039}}, {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", {14, 191, 2812}},
		{"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", {6, 264, 9467}}, {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", {44, 1486}}};
	for (auto& k : KNOWN)
	{
		const auto p = Position::from(k.fen, "");
		CHECK(p);
		for (size_t i = 0; p && i < k.n.size(); i++) CHECK(ways(*p, (int)i + 1) == k.n[i]);
	}
	// castling by either writing; it's shown and sent as the king goes
	for (const char* c : {"e1g1", "e1h1"})
	{
		const auto p = Position::from("startpos", std::string("e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 ") + c);
		CHECK(p && p->moves() == "e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 e1g1" && p->san().back() == "O-O" && p->now().last.from == 4 && p->now().last.to == 6);
		CHECK(p && p->now().board.at[6] == 'K' && p->now().board.at[5] == 'R' && !p->now().board.at[7] && !p->whiteToMove() && p->at(0).board.at[4] == 'K' && p->at(1).last.to == squareAt("e4"));
	}
	const auto both = Position::from("r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1", "");
	std::string to;
	for (auto& t : both->targets(60)) to += std::to_string(t.square) + (t.capture ? "x " : " ");
	for (const char* s : {"62 ", "63 ", "58 ", "56 "}) CHECK(to.find(s) != to.npos);
	CHECK(to.find('x') == to.npos);
	// en passant is a capture, onto an empty square
	const auto ep = Position::from("startpos", "e2e4 a7a6 e4e5 d7d5");
	bool there = false;
	for (auto& t : ep->targets(squareAt("e5"))) there |= t.square == squareAt("d6") && t.capture;
	CHECK(there);
	Position after = *ep;
	CHECK(after.play("e5d6") && !after.now().board.at[squareAt("d5")] && after.now().material == 1 && after.san().back() == "exd6");
	// a promotion needs its piece, and nothing else may have one
	Position p = *Position::from("8/P6k/8/8/8/8/8/K7 w - - 0 1", "");
	CHECK(p.targets(48).size() == 1 && p.targets(48)[0].promotion && p.uci(48, 56).empty() && p.uci(48, 56, 'k').empty() && p.uci(48, 56, 'n') == "a7a8n" && p.uci(0, 1, 'q').empty());
	CHECK(!p.play("a7a8") && !p.play("a7a8k") && !p.play("a7a8Q") && p.play("a7a8q") && p.san().back() == "a8=Q" && p.now().material == 9);
	CHECK(p.before().plies() == 0 && p.before().now().board.at[48] == 'P');
	// what isn't a move leaves everything as it was
	Position s;
	for (const char* bad : {"", "0000", "e2", "e2e5", "e1e3", "e1e8", "e7e5", "e2e4q", "e2e4 ", "E2E4", "a0a1", "i2i4", "e2e9", "e1g1", "e2e4\n"}) CHECK(!s.play(bad));
	CHECK(s.play({"e2e4\0", 4}) && !s.play({"e7e5\0", 5}) && s.plies() == 1);
	CHECK(s.targets(-1).empty() && s.targets(64).empty() && s.targets(squareAt("e4")).empty() && s.uci(-5, 90).empty());
	for (const char* bad : {"", "x", "8/8/8/8/8/8/8/8 w - - 0 1", "kk6/8/8/8/8/8/8/K7 w - - 0 1", "k7/8/8/8/8/8/8/KR6 w - - 0 1 e2e4 zzzz x", "kR6/8/8/8/8/8/8/K7 w - - 0 1", "k6P/8/8/8/8/8/8/K7 w - - 0 1", "4k3/8/8/4P3/8/8/8/4K3 w - d6 0 1"})
		CHECK(!Position::from(bad, "") || std::string(bad).find("zzzz") != std::string::npos);
	CHECK(Position::from("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", "e5d6") && Position::from("4k3/8/8/8/3Pp3/8/8/4K3 b - d3 0 1", "e4d3"));
	CHECK(!Position::from("startpos", "e2e4 e2e4") && !Position::from("startpos", "nonsense") && Position::from("startpos", "  e2e4   e7e5 ")->plies() == 2);
	const auto check = Position::from("startpos", "e2e4 f7f6 d1h5");
	CHECK(check->now().check == 60 && check->san().back() == "Qh5+" && check->ending() == Ending::None);
}

static void draws()
{
	auto ends = [](const char* fen, const char* moves = "") { const auto p = Position::from(fen, moves); CHECK(p); return p ? p->ending() : Ending::None; };
	CHECK(ends("startpos", "f2f3 e7e5 g2g4 d8h4") == Ending::Checkmate && ends("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1") == Ending::Stalemate);
	// at a hundred and at a hundred and fifty: a stalemate and a mate are still what they are
	CHECK(ends("7k/5Q2/6K1/8/8/8/8/8 b - - 100 90") == Ending::Stalemate && ends("7k/6Q1/6K1/8/8/8/8/8 b - - 150 90") == Ending::Checkmate);
	CHECK(ends("8/8/8/4k3/8/8/8/K7 w - - 0 1") == Ending::Material && ends("8/8/8/4k3/8/8/8/KN6 w - - 0 1") == Ending::Material && ends("8/8/8/4k3/8/8/P7/K7 w - - 0 1") == Ending::None);
	CHECK(ends("8/8/8/4k3/8/8/8/KNN5 w - - 0 1") == Ending::None);
	auto claims = [](const char* fen, const std::string& moves) { return Position::from(fen, moves)->canClaimDraw(); };
	const std::string there = " g1f3 g8f6 f3g1 f6g8";
	CHECK(!claims("startpos", there) && claims("startpos", there + there) && !claims("startpos", there + there + " e2e4"));
	CHECK(!claims("4k3/8/8/8/8/8/8/R3K3 w - - 98 80", "a1a2") && claims("4k3/8/8/8/8/8/8/R3K3 w - - 98 80", "a1a2 e8e7") && !claims("7k/5Q2/6K1/8/8/8/8/8 b - - 100 90", ""));
	CHECK(ends("4k3/8/8/8/8/8/8/R3K3 w - - 149 99", "a1a2") == Ending::Moves75 && ends("4k3/8/8/8/8/8/8/R3K3 w - - 148 99", "a1a2") == Ending::None);
}

static void onBoard()
{
	BoardInput b;
	auto x = [&](const char* s) { return b.column(squareAt(s)) * 60 + 30; };
	auto y = [&](const char* s) { return b.row(squareAt(s)) * 60 + 30; };
	auto tap = [&](const char* s) { b.pointer(Pointer::Down, x(s), y(s)); b.pointer(Pointer::Up, x(s), y(s)); };
	auto drag = [&](const char* s, const char* t, Pointer::Kind end = Pointer::Up) {
		b.pointer(Pointer::Down, x(s), y(s));
		b.pointer(Pointer::Move, (x(s) + x(t)) / 2, (y(s) + y(t)) / 2);
		b.pointer(Pointer::Move, x(t), y(t));
		const bool d = b.dragging();
		b.pointer(end, x(t), y(t));
		return d;
	};
	Position p;
	b.show(p, true);
	for (bool black : {false, true})
	{
		b.turn(black);
		tap("e2");
		CHECK(b.selected() == squareAt("e2") && b.targets().size() == 2);
		tap("e4");
		CHECK(b.take() == "e2e4" && b.take() == "" && b.selected() == -1);
		CHECK(drag("g1", "f3") && b.take() == "g1f3");
		CHECK(drag("g1", "g5") && b.take() == "" && b.selected() == squareAt("g1") && !b.dragging());	// back, and still picked
		tap("d2");	// another one instead
		CHECK(b.selected() == squareAt("d2"));
		tap("d2");
		CHECK(b.selected() == -1);
		tap("d2"); tap("d5");
		CHECK(b.selected() == -1 && b.take() == "");
		tap("e7");
		CHECK(b.selected() == -1 && !drag("e7", "e5") && b.take() == "");
		CHECK(drag("e2", "e4", Pointer::Cancel) && b.take() == "" && !b.dragging());	// a second finger
		b.pointer(Pointer::Up, x("e4"), y("e4"));
		CHECK(b.take() == "");
		b.cancel();
		// slid from one square onto another without having been a piece
		b.pointer(Pointer::Down, x("e4"), y("e4")); b.pointer(Pointer::Move, x("e2"), y("e2")); b.pointer(Pointer::Up, x("e2"), y("e2"));
		CHECK(b.selected() == -1);
		// off the board
		b.pointer(Pointer::Down, x("e2"), y("e2")); b.pointer(Pointer::Move, 600, 100);
		CHECK(b.dragging() && b.over() == -1);
		b.pointer(Pointer::Up, 600, 100);
		CHECK(b.take() == "");
		b.cancel();
		// the d-pad goes by what's seen: from the king, two up on the screen for White's side below
		b.press(Button::Up);
		CHECK(b.cursor() == squareAt("e1"));
		b.press(black ? Button::Down : Button::Up);
		b.press(Button::A);
		CHECK(b.selected() == squareAt("e2"));
		b.press(black ? Button::Down : Button::Up); b.press(black ? Button::Down : Button::Up); b.press(Button::A);
		CHECK(b.take() == "e2e4" && b.cursor() == squareAt("e4"));
		b.press(Button::Left);
		CHECK(b.cursor() == squareAt(black ? "f4" : "d4"));
		CHECK(!b.press(Button::B));
		tap("h5");
		CHECK(b.cursor() == -1);
	}
	b.turn(false);
	// castling: onto the king's square, onto the rook, and the rook can still be dragged by itself
	p = *Position::from("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "");
	b.show(p, true);
	tap("e1"); tap("g1");
	CHECK(b.take() == "e1g1");
	tap("e1"); tap("a1");
	CHECK(b.take() == "e1c1");
	tap("e1");
	CHECK(drag("h1", "h5") && b.take() == "h1h5");
	// a promotion is asked for; elsewhere calls it off
	p = *Position::from("1n5k/P7/8/8/8/8/p7/1N5K w - - 0 1", "");
	b.show(p, true);
	drag("a7", "b8");
	CHECK(b.asking() && b.take() == "" && b.askedSquare(0) == squareAt("b8") && b.askedSquare(3) == squareAt("b5"));
	tap("b7");
	CHECK(b.take() == "a7b8r" && !b.asking());
	tap("a7"); tap("a8"); tap("h4");
	CHECK(!b.asking() && b.take() == "" && b.selected() == -1);
	for (bool black : {false, true})
	{
		b.turn(black);
		tap("a7"); tap("a8");
		b.press(Button::A);	// shows which first
		CHECK(b.asking() && b.askedChosen() == 0);
		b.press(black ? Button::Up : Button::Down);
		CHECK(b.askedChosen() == 1);
		b.press(black ? Button::Down : Button::Up); b.press(black ? Button::Down : Button::Up);
		CHECK(b.askedChosen() == 3);
		b.press(Button::A);
		CHECK(b.take() == "a7a8n");
		tap("a7"); tap("a8"); b.press(Button::B);
		CHECK(!b.asking() && b.take() == "");
	}
	b.turn(false);
	p.play("a7a8q");
	b.show(p, true);
	drag("a2", "a1");
	CHECK(b.asking() && b.askedSquare(3) == squareAt("a4"));
	tap("a1");
	CHECK(b.take() == "a2a1q");
	// the position changes under the finger
	p = Position();
	b.show(p, true);
	b.pointer(Pointer::Down, x("g1"), y("g1")); b.pointer(Pointer::Move, x("g2"), y("g2"));
	Position q = *Position::from("startpos", "e2e4 e7e5");
	b.show(q, true);
	CHECK(b.dragging() && b.targets().size() == 3);
	b.pointer(Pointer::Up, x("e2"), y("e2"));
	CHECK(b.take() == "g1e2");
	b.pointer(Pointer::Down, x("g1"), y("g1")); b.pointer(Pointer::Move, x("g2"), y("g2"));
	q.play("g1f3");
	b.show(q, true);
	CHECK(!b.dragging() && b.selected() == -1);
	b.show(q, false);
	tap("e5"); CHECK(b.selected() == -1);
	b.press(Button::Up); b.press(Button::A); CHECK(b.selected() == -1);
}

static void puzzles()
{
	// as people write moves: with a column, a row, castling, a promotion, en passant
	auto san = [](const char* moves) { const auto p = Position::fromSan(moves); return p ? p->moves() : std::string("none"); };
	CHECK(san("") == "" && san("e4 e5 Nf3 Nc6 Bb5 a6 O-O") == "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 e1g1");
	CHECK(san("d4 d5 Nc3 Nc6 Bf4 Bf5 Qd2 Qd7 O-O-O O-O-O") == "d2d4 d7d5 b1c3 b8c6 c1f4 c8f5 d1d2 d8d7 e1c1 e8c8");
	CHECK(san("e4 a6 e5 d5 exd6") == "e2e4 a7a6 e4e5 d7d5 e5d6" && san("h4 g5 hxg5 h6 gxh6 Nf6 h7 Rg8 h8=N") == "h2h4 g7g5 h4g5 h7h6 g5h6 g8f6 h6h7 h8g8 h7h8n");
	CHECK(san("d4 d5 Nf3 Nf6 Nbd2") == "d2d4 d7d5 g1f3 g8f6 b1d2" && san("d4 d5 Nf3 Nf6 Nd2") == "none");
	for (const char* bad : {"e5", "e4 e5 O-O", "e4 e5 Ke3", "N", "+", "=Q", "e9", "e4 e5 Qh5x", "a4 h5 a5 h4 a6 h3 axb7 hxg2 bxa8", "e4\te5"}) CHECK(san(bad) == "none");
	// every move of games made up at random is found again by what it's called
	unsigned seed = 5;
	auto roll = [&seed](size_t n) { seed = seed * 1103515245 + 12345; return (size_t)(seed >> 16) % n; };
	for (int game = 0; game < 60; game++)
	{
		Position p;
		for (int i = 0; i < 120 && p.ending() == Ending::None; i++)
		{
			std::vector<std::string> all;
			for (int s = 0; s < 64; s++)
				if (const char c = p.now().board.at[s]; c && !!isupper((unsigned char)c) == p.whiteToMove())
					for (auto& t : p.targets(s)) all.push_back(p.uci(s, t.square, t.promotion ? "qrbn"[roll(4)] : 0));
			CHECK(p.play(all[roll(all.size())]));
		}
		std::string names;
		for (auto& s : p.san()) names += s + " ";
		CHECK(san(names.c_str()) == p.moves());
	}

	auto text = [](const std::string& pgn, int ply, const std::string& solution, const std::string& more = "") {
		return "{\"game\":{\"pgn\":\"" + pgn + "\"},\"puzzle\":{\"id\":\"abcde\",\"rating\":1500,\"plays\":7,\"initialPly\":" + std::to_string(ply) + ",\"solution\":[" + solution + "]" + more + "}}";
	};
	const std::string legal = "e4 e5 Nf3 Nc6 Bc4 d6 Nc3 Bg4 h3 Bh5", line = "\"f3e5\",\"h5d1\",\"c4f7\",\"e8e7\",\"c3d5\"";
	auto p = Puzzle::read(text(legal, 9, line, ",\"fen\":\"r2qkbnr/ppp2ppp/2np4/4p2b/2B1P3/2N2N1P/PPPP1PP1/R1BQK2R w KQkq - 1 6\""));
	CHECK(p && p->id == "abcde" && p->rating == 1500 && p->plays == 7 && p->white && p->start() == 10 && p->position().plies() == 10 && !p->answers() && !p->solved());
	if (!p) return;
	CHECK(p->play("a2a3") == Puzzle::Wrong && p->play("e2e4") == Puzzle::Wrong && p->wrong == 1 && p->position().plies() == 10 && !p->answer());
	CHECK(p->play("f3e5") == Puzzle::Right && p->answers() && p->play("c4f7") == Puzzle::Wrong && p->wrong == 1 && p->answer() && !p->answers() && p->position().plies() == 12);
	CHECK(p->play("c4f7") == Puzzle::Right && p->answer() && p->play("c3d5") == Puzzle::Solved && p->solved() && !p->answers() && !p->answer() && p->play("a2a3") == Puzzle::Wrong && p->wrong == 1);
	p->again();
	CHECK(!p->solved() && !p->wrong && p->position().plies() == 10 && p->play("f3e5") == Puzzle::Right);
	// another mate than the one that's written is right too, and ends it
	p = Puzzle::read(text("f3 e5 g4", 2, "\"d8g5\",\"a2a3\",\"g5g4\""));
	CHECK(p && !p->white && p->play("d8h4") == Puzzle::Solved && p->solved() && !p->wrong);
	// shown move by move, and the piece that's to be moved
	p = Puzzle::read(text(legal, 9, line));
	CHECK(p && p->piece() == 21 && p->show() && p->piece() == -1 && p->show() && p->piece() == 26 && p->show() && p->show() && !p->solved() && p->show() && p->solved() && !p->show() && p->piece() == -1 && !p->wrong);
	CHECK(Puzzle::readAll("{\"puzzles\":[" + text(legal, 9, line) + ",{}," + text("f3 e5 g4", 2, "\"d8h4\"") + "]}").size() == 2 && Puzzle::readAll("").empty() && Puzzle::readAll("{\"puzzles\":5}").empty());
	// castling, written either way
	for (const char* m : {"\"e1g1\"", "\"e1h1\""}) { p = Puzzle::read(text("e4 e5 Nf3 Nc6 Bb5 a6", 5, m)); CHECK(p && p->play(p->position().uci(4, 6)) == Puzzle::Solved); }
	p = Puzzle::read(text(legal, 9, "\"f3e5\",\"h5d1\""));	// (an answer at the end is nobody's to find)
	CHECK(p && p->play("f3e5") == Puzzle::Solved);
	for (const std::string& bad : {std::string(), std::string("{}"), std::string("[1]"), text(legal, 8, line), text(legal, 9, ""), text(legal, 9, "\"f3f6\""), text(legal, 9, "5"), text("", -1, line), text("e4 e4", 1, line),
		text(legal, 9, line, ",\"fen\":\"8/8/8/8/8/8/8/8 w - - 0 1\""), text(legal, 9, line, ",\"fen\":\"no\"")}) CHECK(!Puzzle::read(bad));
}

static void localGame()
{
	char dir[] = "/tmp/chess-local-XXXXXX";
	CHECK(mkdtemp(dir));
	const std::string f = std::string(dir) + "/local.game";
	{
		LocalGame g(dir);
		CHECK(!g.position().plies() && !g.takeBack() && !g.play("e2e5") && !g.unsaved() && !LocalGame::kept(dir));
		CHECK(g.play("e2e4") && g.play("e7e5") && g.unsaved() && g.save() && !g.unsaved() && LocalGame::kept(dir));
	}
	{
		LocalGame g(dir);
		CHECK(g.position().moves() == "e2e4 e7e5" && g.end() == LocalGame::End::None);
		CHECK(g.takeBack() && g.takeBack() && g.save() && !LocalGame::kept(dir) && g.save());
		for (const char* m : {"f2f3", "e7e5", "g2g4"}) CHECK(g.play(m));
		CHECK(g.save() && LocalGame::kept(dir) && g.play("d8h4") && g.end() == LocalGame::End::Checkmate && g.winner() == 'b' && !g.play("a2a3") && !g.takeBack());
		CHECK(g.save() && !LocalGame::kept(dir));
		g.fresh();
		CHECK(g.play("d2d4") && g.end() == LocalGame::End::None);
		g.resign();
		CHECK(g.winner() == 'w' && g.end() == LocalGame::End::Resigned);
		g.draw();
		CHECK(g.end() == LocalGame::End::Resigned);
		// a draw both agree to needs no third time and no 50 moves
		g.fresh();
		CHECK(g.play("d2d4") && g.save() && LocalGame::kept(dir) && !g.position().canClaimDraw());
		g.draw();
		CHECK(g.end() == LocalGame::End::Agreed && !g.winner() && !g.play("d7d5") && !g.takeBack() && g.save() && !LocalGame::kept(dir));
	}
	for (const char* bad : {"", "\n", "nonsense\ne2e4\n", "startpos\ne2e4 e2e4\n"})
	{
		std::ofstream(f, std::ios::trunc) << bad;
		LocalGame g(dir);
		CHECK(!g.position().plies() && g.end() == LocalGame::End::None && !LocalGame::kept(dir) && access((f + ".bad").c_str(), F_OK) == 0);
	}
	unlink((f + ".bad").c_str());
	std::ofstream(f, std::ios::trunc) << "startpos\r\ne2e4\r\n";
	{ LocalGame g(dir); CHECK(g.position().plies() == 1); }
	unlink(f.c_str());
	LocalGame g(std::string(dir) + "/none");
	CHECK(g.play("e2e4") && !g.save());
	rmdir(dir);
}

static void secrets()
{
	// RFC 4648 and RFC 7636's own examples
	CHECK(base64url("") == "" && base64url("f") == "Zg" && base64url("fo") == "Zm8" && base64url("foo") == "Zm9v" && base64url("\xfb\xff") == "-_8");
	CHECK(challenge("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk") == "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM");
	const std::string a = randomText(48), b = randomText(48);
	CHECK(a.size() == 64 && b.size() == 64 && a != b && goodToken(a));
	CHECK(sameSecret("abc", "abc") && !sameSecret("abc", "abd") && !sameSecret("abc", "ab") && !sameSecret("", "a"));
	CHECK(!goodToken("lip_abc\r\nX: y") && !goodToken("") && !goodToken("lip abc defg") && goodToken("lip_abcdefgh"));
	Account me = {"lio_abcdefgh", "me", "Me", 2000000000};
	Account back = readAccount(writeAccount(me));
	CHECK(back && back.token == me.token && back.id == "me" && back.name == "Me" && back.expires == me.expires);
	me.expires = 0;
	CHECK(readAccount(writeAccount(me)).expires == 0 && daysLeft(me, 5) == -1);
	CHECK(!readAccount("") && !readAccount("token=lio_abcdefgh\n") && !readAccount("id=me\ntoken=\n") && !readAccount("token=a b c d e f g\nid=me\n"));
	me.expires = 86400 * 20;
	CHECK(daysLeft(me, 86400 * 6 - 1) == 14 && daysLeft(me, 86400 * 30) == 0);
	// what a sign-in allows: one from before puzzles counted says nothing of them
	me.puzzles = true;
	CHECK(readAccount(writeAccount(me)).puzzles && !back.puzzles && !readAccount("token=lio_abcdefgh\nid=me\n").puzzles);
	CHECK(allows(SCOPE) == Allows::All && allows(scopeWords()) == Allows::All && allows("puzzle:write,board:play,puzzle:read") == Allows::All);
	CHECK(allows("board:play") == Allows::Play && allows("board:play,puzzle:write") == Allows::Play && allows("") == Allows::Wrong);
	CHECK(allows("puzzle:read,puzzle:write") == Allows::Wrong && allows("board:play,email:read") == Allows::Wrong && allows("board:playx") == Allows::Wrong);
}

static void solves(const std::string& d)
{
	struct Sent { std::string path, body; Solves::Then then; };
	std::vector<Sent> sent;
	int rating = 0, barred = 0;
	auto fresh = [&] {
		auto s = std::make_unique<Solves>();
		s->start(d, [&](const std::string& p, const std::string& b, Solves::Then t) { sent.push_back({p, b, t}); }, [&](int r, bool) { rating = r; }, [&] { barred++; });
		return s;
	};
	auto answer = [](long status, const std::string& body) { HttpResult r; r.status = status; r.body = body; return r; };
	const std::string file = d + "/solves.conf";
	auto s = fresh();
	s->tick(1, "me");
	CHECK(sent.empty());
	CHECK(s->add("me", {"aaaaa", "mix", true, true}) && !s->add("me", {"aaaaa", "mix", false, true}) && !s->add("me", {"a\"b", "mix", true, true}) && !s->add("", {"zzzzz", "mix", true, true}));
	s->tick(1, "");
	CHECK(sent.empty());
	s->tick(1, "me");
	CHECK(s->add("me", {"bbbbb", "fork", false, true}) && s->add("me", {"ccccc", "fork", true, false}) && s->add("me", {"ddddd", "mix", true, true}));
	s->tick(1, "me");
	CHECK(sent.size() == 1 && sent[0].path == "/api/puzzle/batch/mix?nb=0" && sent[0].body == "{\"solutions\":[{\"id\":\"aaaaa\",\"win\":true,\"rated\":true}]}");
	sent[0].then(answer(200, "{\"glicko\":{\"rating\":1507.6,\"deviation\":60},\"rounds\":[{\"id\":\"aaaaa\",\"win\":true,\"ratingDiff\":7}]}"));
	CHECK(rating == 1508 && s->change("aaaaa") == 7 && !s->waiting("aaaaa") && s->waiting("bbbbb") && !s->change("bbbbb"));
	// those of a kind together; kept while there's no answer, and for the next time
	s->tick(1, "me");
	CHECK(sent.size() == 2 && sent[1].path == "/api/puzzle/batch/fork?nb=0" && sent[1].body.find("ccccc\",\"win\":true,\"rated\":false") != std::string::npos && sent[1].body.find("ddddd") == std::string::npos);
	sent[1].then(answer(0, ""));
	s->keep(bootMs());
	CHECK(access(file.c_str(), F_OK) != 0);	// (not at once)
	s->keep(bootMs() + 2000);
	s->tick(bootMs(), "me");
	CHECK(sent.size() == 2 && access(file.c_str(), F_OK) == 0);
	s = fresh();
	CHECK(s->waiting("bbbbb") && s->waiting("ddddd"));
	s->tick(1, "me");
	CHECK(sent.size() == 3 && sent[2].body == sent[1].body);
	// another account: what was the first one's is dropped, its late answer too
	CHECK(s->add("you", {"bbbbb", "mix", true, true}));
	sent[2].then(answer(200, "{\"glicko\":{\"rating\":2000},\"rounds\":[]}"));
	CHECK(rating == 1508 && s->waiting("bbbbb") && !s->waiting("ddddd"));
	s->tick(1, "you");
	sent[3].then(answer(403, ""));
	CHECK(barred == 1 && !s->waiting("bbbbb") && access(file.c_str(), F_OK) != 0);
	std::ofstream(file) << "me\nok123 mix 1 1\n\"x\" mix 1 1\nshort mix 1\nodd22 mix 2 1\n../x y 1 1\n";
	s = fresh();
	s->tick(1, "me");
	CHECK(sent.size() == 5 && sent[4].body == "{\"solutions\":[{\"id\":\"ok123\",\"win\":true,\"rated\":true}]}");
	CHECK(!readGlicko("") && !readGlicko("{\"glicko\":{\"rating\":\"x\"}}") && !readGlicko("{\"glicko\":{\"rating\":1e99}}"));
	removeWhole(file);
}

static void web()
{
	std::map<std::string, std::string> q;
	CHECK(readQuery("code=liu_a%2Bb&state=x+y&e", q) && q["code"] == "liu_a+b" && q["state"] == "x y" && q.count("e"));
	for (const char* bad : {"a=1&a=2", "a=%", "a=%4", "a=%zz", "%00=1", "a=%00"}) { q.clear(); CHECK(!readQuery(bad, q)); }
	CHECK(urlEncode("http://1.2.3.4:80/a b") == "http%3A%2F%2F1.2.3.4%3A80%2Fa%20b" && htmlText("<a href='x'>&\"") == "&lt;a href=&#39;x&#39;&gt;&amp;&quot;");
	const std::string good = "GET /abc/cb?code=1&state=2 HTTP/1.1\r\nhOsT:  1.2.3.4:8090 \r\nAccept: */*\r\n\r\n";
	for (size_t size = 1; size <= good.size(); size++)
	{
		WebReader r;
		WebReader::State s = WebReader::More;
		for (size_t i = 0; i < good.size(); i += size) s = r.feed(good.data() + i, std::min(size, good.size() - i));
		CHECK(s == WebReader::Done && r.request().path == "/abc/cb" && r.request().host == "1.2.3.4:8090" && r.request().query.at("code") == "1");
	}
	auto refused = [](const std::string& s) { WebReader r; return r.feed(s.data(), s.size()) == WebReader::Failed ? r.error() : 0; };
	CHECK(refused("POST / HTTP/1.1\r\nHost: a\r\n\r\n") == 405 && refused("\x16\x03\x01") == 400 && refused("GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n") == 400);
	CHECK(refused("GET http://a/ HTTP/1.1\r\n\r\n") == 400 && refused("GET /?a=%x HTTP/1.1\r\n\r\n") == 400 && refused("GET / HTTP/1.1\r\nContent-Length: 5\r\n\r\n") == 400);
	CHECK(refused("GET /" + std::string(20000, 'a')) == 400 && refused("GET\r\n\r\n") == 400 && refused("GET / HTTP/1.1\r\nnothing\r\n\r\n") == 400);
	WebReply r;
	r.body = "hello";
	CHECK(r.bytes(true).find("hello") == std::string::npos && r.bytes(true).find("Content-Length: 5") != std::string::npos && r.bytes(false).find("\r\n\r\nhello") != std::string::npos);
}

static void tvGame()
{
	const std::string players = R"("players":[{"color":"white","user":{"name":"a","id":"a"},"rating":1},{"color":"black","user":{"name":"b","id":"b"},"rating":2}])";
	auto featured = [&](const char* id, const char* fen) { return readTv(std::string(R"({"t":"featured","d":{"id":")") + id + R"(","orientation":"white",)" + players + R"(,"fen":")" + fen + "\"}}"); };
	const char* const one = "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2";
	const char* const two = "rnbqkbnr/pppp1ppp/8/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 1 2";
	const auto move = readTv(std::string(R"({"t":"fen","d":{"fen":")") + one + R"(","lm":"e7e5","wc":200,"bc":100}})");
	const auto a = featured("g1", one), later = featured("g1", two), other = featured("g2", one);
	CHECK(move && a && later && other);
	if (!move || !a || !later || !other) return;
	TvGame g;
	g.take(*move, 0);
	CHECK(!g.known);
	g.take(*a, 0);
	g.take(*move, 1000);
	CHECK(g.known && g.last.to == squareAt("e5") && g.white.left(3000) == 198 && g.black.left(3000) == 100);
	// a sleep of ten minutes: no 0:00 for a clock nobody has seen run out
	CHECK(g.clocks(601000) && !g.quiet(601000) && !g.nextChange(601000));
	g.lost(601000 - TvGame::CLOCKS);
	CHECK(g.known && !g.clocks(601000) && !g.quiet(601000) && g.last.to == squareAt("e5"));
	// back in the same game: what was known is shown only if nobody has moved since
	g.take(*a, 11000);
	CHECK(g.clocks(11000) && g.last.to == squareAt("e5") && g.white.left(11000) == 190 && g.black.left(11000) == 100);
	g.take(*later, 601000);
	CHECK(g.last.to == -1 && g.last.from == -1 && !g.board.whiteToMove && g.white.left(601000) == -1 && g.black.left(601000) == -1);
	// a short break
	g.take(*move, 602000);
	g.lost(610000); g.lost(612000);
	CHECK(g.quiet(614900) && g.clocks(614900) && g.nextChange(612000) == 615000);
	CHECK(!g.quiet(615000) && g.clocks(619900) && g.nextChange(615000) == 620000 && !g.clocks(620000) && !g.nextChange(620000));
	g.take(*move, 602000);
	g.take(*other, 603000);
	CHECK(g.last.to == -1);
}

static GameEvent full(const std::string& moves, const char* clock = R"(,"clock":{"initial":300000,"increment":3000})", int w = 300000, int b = 300000, const char* status = "started", const char* more = "")
{
	const auto e = readGame(R"({"id":"abcd1234","variant":{"key":"standard"},"speed":"blitz","rated":false,"white":{"id":"me","name":"Me","rating":1500,"provisional":true,"title":null},"black":{"aiLevel":3},"initialFen":"startpos")"
		+ std::string(clock) + R"(,"type":"gameFull","state":{"type":"gameState","moves":")" + moves + "\",\"wtime\":" + std::to_string(w) + ",\"btime\":" + std::to_string(b) + ",\"status\":\"" + status + "\"" + more + "}}");
	CHECK(!!e);
	return *e;
}
static GameEvent state(const std::string& moves, int w = 300000, int b = 300000, const char* status = "started", const char* more = "")
{
	const auto e = readGame("{\"type\":\"gameState\",\"moves\":\"" + moves + "\",\"wtime\":" + std::to_string(w) + ",\"btime\":" + std::to_string(b) + ",\"status\":\"" + status + "\"" + more + "}");
	CHECK(!!e && e->kind == GameEvent::State);
	return *e;
}

static void clocks()
{
	ChessClock c;
	c.timed = c.runs = true; c.whiteMoves = true; c.white = 21500; c.black = 60000; c.at = 1000;
	CHECK(c.left(true, 1000) == 21500 && c.left(true, 3000) == 19500 && c.left(false, 9000) == 60000 && c.left(true, 500) == 21500);
	CHECK(c.msToNext(1000) == 501 && ChessClock::text(c.left(true, 1501)) == "0:20" && ChessClock::text(c.left(true, 1500)) == "0:21");
	CHECK(c.left(true, 1000 + 21500) == 0 && c.left(true, 99999999) == 0 && c.msToNext(99999999) == -1);
	CHECK(ChessClock::text(9990) == "9.9" && ChessClock::text(10000) == "0:10" && ChessClock::text(0) == "0.0" && ChessClock::text(3599999) == "59:59" && ChessClock::text(10800000) == "3:00:00");
	c.white = 10000;
	CHECK(c.msToNext(1000) == 1 && ChessClock::text(c.left(true, 1001)) == "9.9" && c.msToNext(1001) == 100);
	c.runs = false;
	CHECK(c.msToNext(1000) == -1 && c.left(true, 50000) == 10000);
}

static void session()
{
	using C = Session::Command;
	using N = Session::Notice;
	{	// an ordinary game, with the answer and the stream in either order
		Session s("abcd1234", "me");
		CHECK(!s.known() && !s.canPlay() && !s.over() && !s.play("e2e4", 0) && !s.resign(0));
		s.take(state("e2e4"), 1);	// (belongs to nothing)
		CHECK(!s.known());
		s.take(full(""), 1000);
		CHECK(s.known() && s.white() && s.computer() && s.them().computer == 3 && s.us().guess && s.canPlay() && s.canAbort() && !s.canTakeBack() && !s.clock().runs);
		CHECK(!s.play("e2e5", 1) && s.play("e2e4", 1000) && !s.play("d2d4", 1000) && s.sending() && s.position().plies() == 1 && !s.canPlay());
		auto c = s.commands();
		CHECK(c.size() == 1 && c[0].kind == C::Move && c[0].uci == "e2e4" && s.commands().empty());
		s.answer(c[0].number, 200, "", 1100);
		CHECK(s.sending() && s.nextTick() == 6100);
		s.take(state("e2e4"), 1200);
		CHECK(!s.sending() && !s.nextTick() && !s.clock().runs && !s.ourTurn());
		s.take(state("e2e4 e7e5"), 1300);
		CHECK(s.canPlay() && s.clock().runs && s.clock().left(true, 2300) == 299000 && s.canTakeBack() && !s.canAbort());
		CHECK(s.play("g1f3", 2000)); c = s.commands();
		s.take(state("e2e4 e7e5 g1f3"), 2100); s.answer(c[0].number, 200, "", 2200); s.tick(99999);
		CHECK(!s.sending() && s.notice() == N::None && !s.reopen() && !s.nextTick());
		s.take(state("e2e4 e7e5 g1f3 b8c6"), 2300);
		// two moves back at once; nothing else goes meanwhile. The clocks go on although a game this short has none that run
		CHECK(s.takeBack(2400) && !s.canPlay() && !s.play("f1b5", 2400) && !s.canTakeBack()); c = s.commands();
		CHECK(c.size() == 1 && c[0].kind == C::TakeBack);
		s.answer(c[0].number, 200, "", 2450);
		CHECK(!s.canPlay());
		s.take(state("e2e4 e7e5"), 2500);
		CHECK(s.canPlay() && s.takeBack(2600)); c = s.commands();
		s.take(state(""), 2700); s.answer(c[0].number, 200, "", 2800);
		CHECK(s.canPlay() && s.clock().runs && s.position().plies() == 0 && !s.canTakeBack() && s.canAbort() && !s.nextTick());
		CHECK(s.resign(2900) && s.commands()[0].kind == C::Abort);
		s.take(state("", 300000, 300000, "aborted"), 3000);
		CHECK(s.over() && !s.result() && !s.canResign() && !s.canPlay() && !s.clock().runs);
	}
	{	// the computer's move came while the stream was being opened: asked for, less and less often; never while it's our move
		Session s("abcd1234", "me");
		s.take(full(""), 0); CHECK(!s.nextTick());
		s.take(full("e2e4"), 100); CHECK(s.nextTick() == 5100); s.tick(5000); CHECK(!s.reopen());
		s.tick(5100); CHECK(s.reopen() && !s.connected() && !s.nextTick());
		s.take(full("e2e4"), 5200); CHECK(s.nextTick() == 20200); s.tick(20200); CHECK(s.reopen());
		s.take(full("e2e4 e7e5"), 20300); CHECK(!s.nextTick() && s.canPlay());
		s.take(full("e2e4 e7e5 g1f3"), 20400); CHECK(s.nextTick() == 25400); s.take(state("e2e4 e7e5 g1f3 b8c6"), 20500); CHECK(!s.nextTick());
	}
	{	// castling is written in two ways
		Session s("abcd1234", "me");
		s.take(full("e2e4 e7e5 g1f3 b8c6 f1c4 f8c5"), 0);
		CHECK(s.play("e1h1", 1)); s.commands();
		s.take(state("e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 e1g1"), 2);
		CHECK(!s.sending() && s.position().san().back() == "O-O");
	}
	{	// no answer, but it was played
		Session s("abcd1234", "me");
		s.take(full(""), 0); s.play("e2e4", 1); const int n = s.commands()[0].number;
		s.answer(n, 0, "", 10);
		CHECK(s.reopen() && !s.reopen() && !s.connected() && s.sending() && s.position().plies() == 1);
		s.take(state("e2e4"), 11);	// (the old connection's)
		CHECK(s.sending());
		s.take(full("e2e4 e7e5"), 20);
		CHECK(!s.sending() && s.canPlay() && s.commands().empty() && s.notice() == N::None);
	}
	{	// no answer and not played: again, but never before the whole game has been told anew
		Session s("abcd1234", "me");
		s.take(full(""), 0); s.play("e2e4", 1); int n = s.commands()[0].number;
		s.answer(n, 503, "", 10); s.tick(100000);
		CHECK(s.commands().empty());
		s.take(full(""), 20); s.tick(20);
		auto c = s.commands();
		CHECK(c.size() == 1 && c[0].uci == "e2e4" && c[0].number != n);
		s.answer(n, 400, "late", 21);	// (of the first try)
		CHECK(s.sending() && s.notice() == N::None);
		// the second one too: longer now
		s.answer(c[0].number, 429, "", 30); s.take(full(""), 40);
		CHECK(s.nextTick() == 2040); s.tick(100); CHECK(s.commands().empty());
		s.lost(false); s.tick(5000); CHECK(s.commands().empty() && !s.nextTick());
		s.take(full(""), 6000); s.tick(8000); c = s.commands();
		CHECK(c.size() == 1);
		// "not your turn": the first one had come through after all
		s.answer(c[0].number, 400, "Not your turn", 8100); s.tick(9000);
		CHECK(s.sending() && s.notice() == N::None);
		s.take(state("e2e4 e7e5"), 9100); s.tick(99999);
		CHECK(!s.sending() && s.notice() == N::None && s.canPlay());
	}
	{	// refused
		Session s("abcd1234", "me");
		s.take(full(""), 0); s.play("e2e4", 1);
		s.answer(s.commands()[0].number, 400, "no", 10); s.tick(1000); CHECK(s.sending());
		s.tick(1510);
		CHECK(!s.sending() && s.notice() == N::Refused && s.why() == "no" && s.notice() == N::None && s.canPlay() && s.position().plies() == 0);
	}
	{	// accepted, and yet not there: not sent again
		Session s("abcd1234", "me");
		s.take(full(""), 0); s.play("e2e4", 1);
		s.answer(s.commands()[0].number, 200, "", 10); s.tick(5010);
		CHECK(s.reopen() && s.sending());
		s.take(full(""), 5100); s.tick(99999);
		CHECK(!s.sending() && s.notice() == N::Lost && s.commands().empty() && s.canPlay());
	}
	{	// a sleep while a move is on its way, and while a resignation is
		Session s("abcd1234", "me");
		s.take(full("e2e4 e7e5"), 0); s.play("g1f3", 1); const int n = s.commands()[0].number;
		s.lost(true);
		CHECK(!s.canPlay() && s.sending());
		s.answer(n, 0, "", 5);
		CHECK(!s.reopen());
		s.take(full("e2e4 e7e5"), 10); s.tick(10);
		CHECK(s.commands().size() == 1);
		s.take(state("e2e4 e7e5 g1f3"), 11);
		CHECK(s.resign(12)); s.commands(); s.lost(true);
		CHECK(!s.canResign());
		s.take(full("e2e4 e7e5 g1f3 b8c6"), 20);
		CHECK(s.canResign() && s.notice() == N::Lost);
		s.take(state("e2e4 e7e5 g1f3 b8c6", 1, 1, "resign", R"(,"winner":"black")"), 30);
		CHECK(s.over() && s.result() == -1 && s.status() == "resign");
	}
	{	// the end leaves nothing on its way
		Session s("abcd1234", "me");
		s.take(full("e2e4 e7e5"), 0); s.play("g1f3", 1);
		s.take(state("e2e4 e7e5", 0, 1, "outoftime", R"(,"winner":"black")"), 2);
		CHECK(s.over() && !s.sending() && s.commands().empty() && s.position().plies() == 2);
		s.answer(1, 200, "", 3); s.tick(99999);
		CHECK(!s.reopen() && s.notice() == N::None);
	}
	{	// what can't be read is asked for again, once
		Session s("abcd1234", "me");
		s.take(full("e2e4"), 0); s.take(state("e2e4 e7e4"), 1);
		CHECK(s.reopen() && s.playable() && s.position().plies() == 1);
		s.take(full("e2e4 e7e5"), 2);
		CHECK(s.playable() && s.canPlay());
		s.take(state("nonsense"), 3); s.take(full("nonsense"), 4);
		CHECK(!s.playable() && !s.canPlay() && !s.over());
		Session t("abcd1234", "somebody"); t.take(full(""), 0);
		CHECK(!t.playable());
	}
	{	// without clocks; and a clock that has run although nobody seems to have moved
		Session s("abcd1234", "me");
		s.take(full("e2e4 e7e5", "", 2147483647, 2147483647), 0);
		CHECK(!s.clock().timed && !s.clock().runs && s.clock().msToNext(5) == -1);
		Session t("abcd1234", "me");
		t.take(full("", R"(,"clock":{"initial":300000,"increment":0})", 290000, 300000), 0);
		CHECK(t.clock().runs);
	}
	CHECK(!readGame("{") && !readGame("[]") && !readGame(R"({"type":"gameState","moves":""})") && readGame(R"({"type":"chatLine","text":"hi"})")->kind == GameEvent::Other);
}

static void people()
{
	using C = Session::Command;
	using N = Session::Notice;
	auto event = [](const std::string& s) { const auto e = readGame(s); CHECK(e); return *e; };
	auto st = [](const std::string& moves, const std::string& more) { return "{\"type\":\"gameState\",\"moves\":\"" + moves + "\",\"wtime\":600000,\"btime\":600000,\"status\":\"started\"" + more + "}"; };
	auto all = [&](const std::string& moves, const std::string& more = "") {
		return event(R"({"type":"gameFull","id":"abcd1234","variant":{"key":"standard"},"rated":true,"white":{"id":"me","name":"Me","rating":1500,"ratingDiff":-6},"black":{"id":"other","name":"Other","rating":1510},"initialFen":"startpos","clock":{"initial":600000,"increment":0},"state":)" + st(moves, more) + "}");
	};
	const std::string two = "e2e4 e7e5", three = two + " g1f3", four = three + " b8c6";
	{	// theirs: refused, which isn't told, so the flag goes on; seen off and on again it's a new one; a move of ours is a no
		Session s("abcd1234", "me");
		s.take(all(two), 0);
		CHECK(s.us().change == -6 && !s.them().change && !s.computer() && s.canOffer() && !s.canTakeBack() && !s.drawOffered());
		s.take(event(st(two, R"(,"bdraw":true)")), 1);
		CHECK(s.drawOffered() && !s.canOffer() && !s.backAsked() && s.canPlay() && s.answerDraw(false, 2) && !s.drawOffered() && s.canPlay());
		auto c = s.commands();
		CHECK(c.size() == 1 && c[0].kind == C::NoDraw);
		s.answer(c[0].number, 200, "", 3); CHECK(s.notice() == N::None);
		s.take(event(st(two, R"(,"bdraw":true)")), 4); CHECK(!s.drawOffered());
		s.take(event(st(two, "")), 5); s.take(event(st(two, R"(,"bdraw":true)")), 6); CHECK(s.drawOffered());
		s.take(event(st(three, R"(,"bdraw":true)")), 7); CHECK(!s.drawOffered());
		s.take(event(st(four, "")), 8); s.take(event(st(four, R"(,"bdraw":true)")), 9); CHECK(s.drawOffered() && s.answerDraw(true, 10));
		c = s.commands(); CHECK(c[0].kind == C::Draw);
		// never got there: it can be answered again
		s.answer(c[0].number, 0, "", 11); CHECK(s.notice() == N::Lost && s.drawOffered());
	}
	{	// ours: said that it's sent, not again for 20 half-moves; moves go on meanwhile
		Session s("abcd1234", "me");
		s.take(all("e2e4"), 0); CHECK(!s.canOffer() && !s.offerDraw(0));
		s.take(all(two), 1); CHECK(s.offerDraw(2) && s.canPlay() && !s.canOffer());
		auto c = s.commands(); s.answer(c[0].number, 200, "", 3);
		CHECK(s.notice() == N::None && !s.canOffer());	// (it says yes to one it ignores)
		s.take(event(st(two, R"(,"wdraw":true)")), 4); CHECK(s.offering() && !s.drawOffered() && s.notice() == N::Offered);
		s.take(event(st(four, "")), 5); CHECK(!s.offering() && !s.canOffer() && s.notice() == N::None);
		// 20 half-moves later it would still be ignored
		std::string m = two;
		for (int i = 0; i < 5; i++) m += " g1f3 g8f6 f3g1 f6g8";
		s.take(event(st(m, "")), 6); CHECK(s.position().plies() == 22 && !s.canOffer());
		s.take(event(st(m + " g1f3", "")), 7); CHECK(s.canOffer());
	}
	{	// ours, cut off by a sleep: it can be made again; and one made before this screen was there counts
		Session s("abcd1234", "me");
		s.take(all(two), 1); s.offerDraw(2); s.commands(); s.lost(true); CHECK(s.notice() == N::Lost);
		s.take(all(two), 3); CHECK(s.canOffer());
		s.take(all(two, R"(,"wdraw":true)"), 4); s.take(event(st(four, "")), 5); CHECK(!s.canOffer() && s.notice() == N::None);
	}
	{	// ours is told of, and then its answer is lost: once is enough
		Session s("abcd1234", "me");
		s.take(all(two), 1); s.offerDraw(2); const int n = s.commands()[0].number; s.take(event(st(two, R"(,"wdraw":true)")), 3); CHECK(s.notice() == N::Offered);
		s.answer(n, 0, "", 4); s.take(event(st(three, R"(,"wdraw":true)")), 5); CHECK(s.notice() == N::None && !s.canOffer());
	}
	{	// refused, then something else is refused: the old offer stays away. Our move is on its way: no yes any more
		Session s("abcd1234", "me");
		s.take(all(two), 0); s.take(event(st(two, R"(,"bdraw":true)")), 1); s.play("g1f3", 2);
		CHECK(s.drawOffered() && !s.canAnswerDraw() && !s.answerDraw(true, 3) && !s.canOffer());
		s.commands(); s.take(event(st(three, R"(,"bdraw":true)")), 4); CHECK(!s.drawOffered());
		s.take(event(R"({"type":"opponentGone","gone":true,"claimWinInSeconds":0})"), 5); CHECK(s.claim(5));
		s.answer(s.commands()[0].number, 400, "no", 6); CHECK(!s.drawOffered() && s.notice() == N::Refused);
	}
	{	// a yes to a wish that was just withdrawn becomes one of ours, and that is taken back
		Session s("abcd1234", "me");
		s.take(all(four), 0); s.take(event(st(four, R"(,"btakeback":true)")), 1); s.answerBack(true, 2); s.commands();
		s.take(event(st(four, R"(,"wtakeback":true)")), 3); const auto c = s.commands(); CHECK(c.size() == 1 && c[0].kind == C::NoBack && s.canPlay());
		// (one asked for in a browser is left alone)
		s.answer(c[0].number, 200, "", 4); s.take(event(st(four, R"(,"wtakeback":true)")), 5); CHECK(s.commands().empty());
	}
	{	// a move back for them: no move goes before the list is shorter
		Session s("abcd1234", "me");
		s.take(all(four), 0); s.take(event(st(four, R"(,"btakeback":true)")), 1);
		CHECK(s.backAsked() && s.canAnswerBack() && s.answerBack(true, 2) && !s.canPlay() && !s.backAsked());
		auto c = s.commands(); CHECK(c[0].kind == C::TakeBack); s.answer(c[0].number, 200, "", 3); CHECK(!s.canPlay());
		s.take(event(st(three, "")), 4); s.take(event(st(four, "")), 5); CHECK(s.canPlay());
		// not while a move is on its way
		s.play("f1b5", 6); s.take(event(st(four, R"(,"btakeback":true)")), 7); CHECK(s.sending() && s.backAsked() && !s.canAnswerBack() && !s.answerBack(true, 8));
	}
	{	// gone: counted down, claimed only while it's their move; back again; refused
		Session s("abcd1234", "me");
		s.take(all(three), 0); s.take(event(R"({"type":"opponentGone","gone":true,"claimWinInSeconds":10})"), 1000);
		CHECK(s.claimAt() == 12000 && !s.canClaim(11999) && s.canClaim(12000));
		s.take(event(R"({"type":"opponentGone","gone":false})"), 2000); CHECK(!s.claimAt());
		s.take(event(R"({"type":"opponentGone","gone":true,"claimWinInSeconds":0})"), 3000);
		CHECK(s.claim(3000) && !s.claim(3000)); auto c = s.commands(); CHECK(c[0].kind == C::Claim);
		s.answer(c[0].number, 400, "no", 3100); CHECK(s.notice() == N::Refused && !s.canClaim(4099) && s.canClaim(4100));
		s.take(event(R"({"type":"opponentGone","gone":true,"claimWinInSeconds":0})"), 4000); s.take(event(st(four, "")), 4100); CHECK(!s.claimAt());
	}
	{	// the first move's time
		Session s("abcd1234", "me");
		s.take(all("", R"(,"expiration":{"idleMillis":5000,"millisToMove":30000})"), 1000); CHECK(s.firstBy() == 26000);
		s.take(event(st("e2e4", "")), 2000); CHECK(!s.firstBy());
	}
	// looking for somebody
	auto game = [](const char* id, const char* speed = "rapid", bool rated = false, bool lobby = true) { Playing g; g.id = id; g.speed = speed; g.rated = rated; g.lobby = lobby; g.playable = true; return g; };
	using A = Seeker::Act;
	auto kinds = [](Seeker& k) { std::string s; for (auto& a : k.acts()) s += "AOWC"[a.kind]; return s; };
	const Wish five{10, 5}, ten{15, 10}, half{30, 0};
	CHECK(five.speed() == "rapid" && ten.speed() == "rapid" && half.speed() == "classical" && ten.form() == "time=15&increment=10&rated=false&color=random");
	{	// the list and the events first, then the search; only the game that fits and is new
		Seeker k; k.begin({10, 0}, 0);
		auto a = k.acts(); CHECK(a.size() == 1 && a[0].kind == A::Ask);
		k.games(a[0].number, true, {game("oldoldol")}, 10); CHECK(kinds(k).empty() && k.phase() == Seeker::Preparing);
		k.listening(true); k.tick(20); CHECK(kinds(k) == "O" && k.phase() == Seeker::Looking && k.since() == 20);
		k.start(game("oldoldol"), 30); k.start(game("aaaaaaaa", "blitz"), 30); k.start(game("aaaaaaaa", "rapid", true), 30); k.start(game("aaaaaaaa", "rapid", false, false), 30); CHECK(k.found().empty());
		k.ended(true, 40); k.start(game("newnewne"), 50); CHECK(k.found() == "newnewne" && k.found().empty() && kinds(k) == "C" && !k.busy() && !k.wants(60) && !k.nextTick());
	}
	{	// nobody; cut off: Lichess is told, and the list is asked again while the Wi-Fi is away
		Seeker k; k.listening(true); k.begin({10, 0}, 0); k.games(k.acts()[0].number, true, {}, 1); k.acts();
		k.ended(false, 100); CHECK(kinds(k) == "W" && k.nextTick() == 5100); k.tick(5100);
		auto a = k.acts(); CHECK(a.size() == 1 && a[0].kind == A::Ask); k.games(a[0].number, false, {}, 5200); CHECK(k.phase() == Seeker::Checking && k.nextTick() == 8200); k.tick(8200);
		k.games(k.acts()[0].number, true, {}, 8300); CHECK(k.phase() == Seeker::NotFound && k.wants(8400));
		k.start(game("newnewne"), 9000); CHECK(k.found() == "newnewne");	// (late, but it's ours)
	}
	{	// called off and begun again at once: the old one goes first, and a game of the old one's is still taken
		Seeker k; k.listening(true); k.begin({10, 0}, 0); k.games(k.acts()[0].number, true, {}, 1); k.acts();
		k.cancel(100); auto w = k.acts(); CHECK(w.size() == 1 && w[0].kind == A::Withdraw && !k.busy() && k.wants(200));
		k.begin({30, 0}, 200); CHECK(kinds(k).empty()); k.done(w[0].number, true, 300);
		auto a = k.acts(); CHECK(a.size() == 2 && a[0].kind == A::Close && a[1].kind == A::Ask);
		k.games(a[1].number, true, {game("newnewne")}, 400); CHECK(k.found() == "newnewne" && !k.busy());
	}
	{	// too late, after half a minute; and an answer from before a cancel is nothing
		Seeker k; k.listening(true); k.begin({10, 0}, 0); const int n = k.acts()[0].number; k.cancel(1); k.games(n, true, {}, 2); CHECK(!k.busy() && kinds(k).empty());
		k.begin({10, 0}, 3); k.games(k.acts()[0].number, true, {}, 4); k.acts(); k.cancel(100); k.done(k.acts()[0].number, true, 100); k.start(game("newnewne"), 30101); CHECK(k.found().empty());
	}
	{	// called off, and the events are away: the list is looked at, twice. Lichess doesn't hear of it: said again, and no new one before
		Seeker k; k.listening(true); k.begin({10, 0}, 0); k.games(k.acts()[0].number, true, {}, 1); k.acts(); k.cancel(100);
		auto w = k.acts(); CHECK(k.nextTick() == 2100); k.tick(2100);	// (it takes long: the connection goes all the same)
		auto a = k.acts(); CHECK(a.size() == 2 && a[0].kind == A::Close && a[1].kind == A::Ask);
		k.done(w[0].number, false, 2200); CHECK(kinds(k).empty() && k.nextTick() == 5200);
		k.games(a[1].number, true, {}, 2300); k.begin({10, 0}, 2400); CHECK(kinds(k).empty());
		k.tick(5200); w = k.acts(); CHECK(w.size() == 1 && w[0].kind == A::Withdraw); k.severed(5300); k.listening(true);
		k.done(w[0].number, true, 5300); CHECK(k.phase() == Seeker::Preparing);	// (the answer of a dead one)
		w = k.acts(); CHECK(w.size() == 1 && w[0].kind == A::Withdraw); k.done(w[0].number, true, 5400);
		a = k.acts(); CHECK(a.size() == 1 && a[0].kind == A::Ask); k.games(a[0].number, true, {}, 5500); CHECK(kinds(k) == "O");
	}
	{	// begun just before it was called off, and only the list tells
		Seeker k; k.listening(true); k.begin({10, 0}, 0); k.games(k.acts()[0].number, true, {}, 1); k.acts(); k.cancel(100);
		k.done(k.acts()[0].number, true, 200); auto a = k.acts(); k.games(a[1].number, true, {}, 300); CHECK(k.nextTick() == 5300); k.tick(5300);
		a = k.acts(); CHECK(a.size() == 1); k.games(a[0].number, true, {game("newnewne")}, 5400); CHECK(k.found() == "newnewne" && !k.nextTick());
	}
	{	// a rated one is begun once more after a minute, and what the first one brings is still taken
		Wish r; r.rated = true;
		Seeker k; k.listening(true); k.begin(r, 0); k.games(k.acts()[0].number, true, {}, 1); k.acts(); CHECK(k.nextTick() == 60001); k.tick(60001);
		auto w = k.acts(); CHECK(w.size() == 1 && w[0].kind == A::Withdraw && k.busy()); k.ended(true, 60050); k.done(w[0].number, true, 60100);
		auto a = k.acts(); CHECK(a.size() == 2 && a[1].kind == A::Ask);
		Seeker l = k; l.start(game("newnewne", "rapid", true), 60150); CHECK(l.found() == "newnewne");
		k.games(a[1].number, true, {}, 60200); CHECK(kinds(k) == "O" && k.phase() == Seeker::Looking && k.since() == 1 && !k.nextTick());
	}
	{	// that renewal meets a bad moment: put off while the events are away, and one failed list isn't the end of it
		Wish r; r.rated = true;
		Seeker k; k.listening(true); k.begin(r, 0); k.games(k.acts()[0].number, true, {}, 1); k.acts();
		k.listening(false); k.tick(60001); CHECK(kinds(k).empty() && k.phase() == Seeker::Looking && k.nextTick() == 65001); k.listening(true); k.tick(65001);
		k.done(k.acts()[0].number, true, 65100); auto a = k.acts(); k.games(a[1].number, false, {}, 65200); CHECK(k.busy() && k.nextTick() == 68200); k.tick(68200);
		a = k.acts(); CHECK(a.size() == 1 && a[0].kind == A::Ask); Seeker l = k; k.games(a[0].number, true, {}, 68300); CHECK(kinds(k) == "O");
		l.games(a[0].number, true, {game("newnewne", "rapid", true)}, 120000); CHECK(l.found() == "newnewne");
	}
	{	// called off while the Wi-Fi is away for minutes: what began meanwhile is found once Lichess has heard of it
		Seeker k; k.listening(true); k.begin({10, 0}, 0); k.games(k.acts()[0].number, true, {}, 1); k.acts(); k.cancel(100);
		int64_t t = 200;
		for (; t < 200000; t += 1000)
		{
			for (auto& a : k.acts()) { if (a.kind == A::Withdraw) k.done(a.number, false, t); if (a.kind == A::Ask) k.games(a.number, false, {}, t); }
			k.tick(t);
		}
		k.acts(); CHECK(k.wants(t)); k.severed(t); auto a = k.acts(); CHECK(a.size() == 1 && a[0].kind == A::Withdraw);
		k.done(a[0].number, true, t + 100); a = k.acts(); CHECK(a.size() == 1 && a[0].kind == A::Ask);
		k.games(a[0].number, true, {game("newnewne")}, t + 200); CHECK(k.found() == "newnewne" && !k.wants(t + 300));
	}
	{	// refused because one goes on that nobody here knows of
		Seeker k; k.listening(true); k.begin({10, 0}, 0); k.games(k.acts()[0].number, true, {}, 1); k.acts(); k.refused(429, "one"); CHECK(kinds(k) == "W" && k.phase() == Seeker::Refused);
	}
	const auto l = readPlayingList(R"({"nowPlaying":[{"gameId":"aaaaaaaa","color":"black","source":"pool","speed":"rapid","rated":true,"variant":{"key":"standard"},"secondsLeft":600,"opponent":{"id":"o","username":"O","rating":1600}}]})");
	CHECK(l && l->size() == 1 && (*l)[0].lobby && (*l)[0].playable && (*l)[0].timed && !(*l)[0].computer && (*l)[0].rival == "O" && (*l)[0].rating == 1600 && !readPlayingList("<html>"));
}
static void games()
{
	auto line = [](const char* type, const char* id, const char* more) {
		return *readAccountEvent(std::string("{\"type\":\"") + type + "\",\"game\":{\"gameId\":\"" + id + R"(","fen":"rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1","color":"black","lastMove":"e2e4","variant":{"key":"standard"},"opponent":{"id":null,"ai":4},"compat":{"bot":false,"board":true})" + more + (strstr(more, "speed") ? "" : R"(,"speed":"correspondence")") + "}}");
	};
	Games g;
	g.open(1, 100);
	CHECK(g.take(line("gameStart", "aaaaaaaa", R"(,"source":"ai","isMyTurn":false)")) && g.take(line("gameStart", "bbbbbbbb", R"(,"source":"ai","isMyTurn":true)")) && g.take(line("gameStart", "cccccccc", R"(,"source":"lobby","secondsLeft":30)")));
	g.open(1, 200);
	auto l = g.list();
	CHECK(l.size() == 2 && l[0].id == "bbbbbbbb" && l[0].mine && !l[0].white && l[0].level == 4 && !l[0].timed && l[0].last.to == squareAt("e4") && l[0].board.at[squareAt("e4")] == 'P' && g.find("cccccccc"));
	CHECK(g.nextTick() == 4100 && !g.tick(4000) && !g.tick(4100) && !g.nextTick());
	// another connection: what it doesn't tell again is over
	g.open(2, 5000); g.take(line("gameStart", "aaaaaaaa", R"(,"source":"ai","secondsLeft":300,"speed":"blitz")"));
	CHECK(g.list().size() == 2 && g.tick(9000) && g.list().size() == 1 && g.list()[0].timed);
	CHECK(g.take(line("gameFinish", "aaaaaaaa", "")) && !g.take(line("gameFinish", "aaaaaaaa", "")) && g.list().empty());
	CHECK(!readAccountEvent(R"({"type":"gameStart","game":{"gameId":"../../x"}})") && readAccountEvent(R"({"type":"challenge"})")->kind == AccountEvent::Other);
	// over: nothing brings it back. Days for each move: not for this app. A clock that runs: gone to
	Playing p; p.id = "aaaaaaaa"; p.computer = p.playable = true; g.put(p); CHECK(g.list().empty());
	g.take(line("gameStart", "dddddddd", R"(,"source":"ai","secondsLeft":86400)")); CHECK(g.list().empty());
	Stream::Openings o;
	CHECK(!o.next(0)); o.undo();
	for (int i = 0; i < 20; i++) CHECK(!o.next(1000 + i));
	CHECK(o.next(5000) == 601000 && !o.next(601000) && o.next(601000) == 601001);
}

static void updates()
{
	CHECK(compareVersions("0.10.0", "0.9.2") > 0 && compareVersions("0.6.0", "0.6.0") == 0 && compareVersions("0.6", "0.6.1") < 0 && compareVersions("1.0.0", "0.99.99") > 0);
	const std::string sum(64, 'a'), name = std::string(APP) + "-1.2.3-aarch64.zip", at = "https://github.com/a/b/releases/download/v1.2.3/" + name;
	auto one = [&](const std::string& tag, const std::string& file, const std::string& url, const std::string& digest, const std::string& size, const std::string& more = "") {
		return "{\"tag_name\":\"" + tag + "\"" + more + ",\"assets\":[{\"name\":\"other.zip\"},{\"name\":\"" + file + "\",\"browser_download_url\":\"" + url + "\",\"digest\":\"" + digest + "\",\"size\":" + size + "}]}";
	};
	Release r;
	CHECK(parseRelease(one("v1.2.3", name, at, "sha256:" + sum, "1000"), r) && r.version == "1.2.3" && r.url == at && r.sha256 == sum && r.size == 1000);
	for (auto& bad : {one("v1.2.3", name, at, "", "1000"), one("v1.2.3", name, at, "sha256:abc", "1000"), one("v1.2.3", name, "http://github.com/x", "sha256:" + sum, "1000"),
		one("v1.2.3", name, at, "sha256:" + sum, "0"), one("v1.2.3", name, at, "sha256:" + sum, "900000000"), one("v1.2.4", name, at, "sha256:" + sum, "1000"),
		one("v../../x", name, at, "sha256:" + sum, "1000"), one("v1.2.3", name, at, "sha256:" + sum, "1000", ",\"draft\":true"), one("v1.2.3", name, at, "sha256:" + sum, "1000", ",\"prerelease\":true"),
		std::string("{}"), std::string("not json"), std::string()}) CHECK(!parseRelease(bad, r));
	CHECK(appFolder("").empty() && appFolder("/bin/").empty() && appFolder("/nowhere/at/all/bin/").empty() && !updateReady("") && !updateReady("/nowhere"));
}

// each board: its squares apart from each other, and everything shown on them apart from the squares
static void boards()
{
	auto line = [](Uint8 v) { const double x = v / 255.; return x <= .04045 ? x / 12.92 : std::pow((x + .055) / 1.055, 2.4); };
	auto bright = [&](SDL_Color c) { return .2126 * line(c.r) + .7152 * line(c.g) + .0722 * line(c.b); };
	auto contrast = [&](SDL_Color a, SDL_Color b) { const double x = bright(a) + .05, y = bright(b) + .05; return x > y ? x / y : y / x; };
	auto apart = [](SDL_Color a, SDL_Color b) { return std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b); };
	auto over = [](SDL_Color c, SDL_Color on) { return mix(on, {c.r, c.g, c.b, 255}, c.a / 255.f); };
	const SDL_Color black = {0, 0, 0, 255};
	for (const BoardColors& b : BOARDS)
	{
		const int before = failed;
		CHECK(contrast(b.light, b.dark) >= 2);
		CHECK(contrast(b.ink, b.light) >= 4.5 && contrast(b.ink, b.lightLast) >= 4.5 && contrast(b.ink, b.darkLast) >= 2.6 && contrast(b.inkDark, b.dark) >= 2.9);
		for (const SDL_Color c : {b.light, b.dark, b.lightLast, b.darkLast}) CHECK(contrast(over(b.mark, c), c) >= 2 && contrast(c, black) >= 3.4 && apart(c, b.picked) >= 70 && apart(c, board::CHECK) >= 110);
		CHECK(apart(b.light, b.lightLast) >= 70 && apart(b.dark, b.darkLast) >= 70 && contrast(b.picked, black) >= 5);
		if (failed != before) printf("  (of %s)\n", b.name);
	}
	setBoard(3);
	CHECK(wood.name == BOARDS[3].name);
	setBoard(99);
	CHECK(wood.name == BOARDS[0].name);
}

int main()
{
	boards();
	updates();
	lines();
	fen();
	tv();
	tvGame();
	rules();
	draws();
	onBoard();
	puzzles();
	localGame();
	clocks();
	session();
	people();
	games();
	secrets();
	web();
	waits();
	json();
	fingers();
	kept();
	printf("%d checks, %d failed\n", checks, failed);
	return failed > 0;
}
