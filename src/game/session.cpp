#include "game/session.h"
#include <algorithm>

namespace app
{
	void Session::take(const GameEvent& e, int64_t at)
	{
		if (e.kind == GameEvent::Gone) { if (live) goneBy = e.gone ? at + e.claimMs : 0; return; }
		if (e.kind == GameEvent::Full)
		{
			if (e.id != id) return;
			about = e;
			// (nothing in it says which side is ours, and Lichess's computer has no name)
			if (e.white.id == account) meWhite = true;
			else if (e.black.id == account) meWhite = false;
			else broken = true;
			if (e.variant != "standard") broken = true;
			time.timed = e.timed;
			if (broken) { state = e.state; live = true; return; }
			apply(e.state, at, true);
		}
		// (a state without the whole game before it belongs to a connection that's being given up)
		else if (e.kind == GameEvent::State && live && !broken) apply(e.state, at, false);
	}

	void Session::apply(const GameState& s, int64_t at, bool full)
	{
		const auto p = Position::from(about.fen, s.moves);
		if (!p)
		{
			// the old position stays. Told anew it may be right; if it isn't, this app can't play it
			if (++bad >= 2) { broken = true; state = s; }
			else open();
			if (full && !state.status.size()) state = s;
			return;
		}
		bad = 0;
		live = true;
		const bool shorter = p->plies() < pos.plies();
		// A move made while the stream was being opened is in neither the whole game nor a line after it
		if (p->plies() != pos.plies() || !full) syncs = 0;
		static constexpr int SYNC[] = {5000, 15000, 60000};
		const bool theirs = p->whiteToMove() != meWhite;
		// (a person may think for long: once is enough)
		syncAt = full && s.going() && theirs && (computer() || !syncs) ? at + (computer() ? SYNC[std::min(syncs, 2)] : 10000) : 0;
		const bool grown = p->plies() > pos.plies(), draw = theirDraw(), back = theirBack(), offered = offering();
		if (full || (grown && !theirs)) goneBy = 0;
		pos = *p;
		state = s;
		// a move of ours is a no; that they're no longer offered may be told later
		hushDraw = !full && theirDraw() && (hushDraw || (draw && grown && theirs));
		hushBack = !full && theirBack() && (hushBack || (back && grown && theirs));
		first = s.firstMs >= 0 ? at + s.firstMs : 0;
		// They begin to run once both have moved, and don't stop again when moves are taken back
		if (pos.plies() >= 2 || (full && time.timed && (s.white != about.initial || s.black != about.initial))) begun = true;
		time.white = s.white;
		time.black = s.black;
		time.at = at;
		time.whiteMoves = pos.whiteToMove();
		time.runs = time.timed && begun && s.going();
		if (!s.going()) { pending = {}; asked = {}; talk = {}; out.clear(); return; }
		// (only this says that an offer has been made: the answer is a yes even if it was ignored)
		if (!computer() && offering() && (!offered || offeredAt < 0))
		{
			offeredAt = (int)pos.plies();
			if (talk.kind == Command::Draw && !talk.reply) talk = {};	// (it got there, whatever becomes of the answer)
			if (!full) say = Notice::Offered;
		}
		// Our yes came too late, and has become a wish of our own to take a move back
		if (asked.yes && ourBack()) { asked = {}; tell(Command::NoBack); }

		// a move taken back, or a whole game that says that what was asked for never came
		if (shorter) asked = {};
		else if (full && asked.failed)
		{
			asked = {};
			say = Notice::Lost;
		}
		if (pending.uci.empty()) return;
		if (pos.plies() != pending.plies) pending = {};	// it's there, or everything is different now
		else if (full && pending.accepted) { pending = {}; say = Notice::Lost; }
		else if (full && pending.unknown && !pending.sendAt)
			// not played, and still our move: again, after a little longer each time
			pending.sendAt = at + (pending.tries < 2 ? 0 : std::min(8000, 500 << std::min(pending.tries, 6)));
	}

	void Session::lost(bool severed)
	{
		live = false;
		pending.sendAt = syncAt = 0;
		if (!severed) return;
		if (sending() && !pending.accepted && !pending.unknown)
		{
			pending.number = 0;
			pending.tries++;
			pending.unknown = true;
			pending.refused = false;
			pending.checkAt = 0;
		}
		if (busy()) asked.failed = true;
		if (talk.number) unsaid(Notice::Lost);
	}

	void Session::unsaid(Notice n)
	{
		// what it was the answer to is still there
		if (talk.kind == Command::NoBack) hushBack = false;
		else if (talk.kind == Command::NoDraw || talk.reply) hushDraw = false;
		else if (talk.kind == Command::Draw) offeredAt = talk.before;
		talk = {};
		say = n;
	}

	void Session::answer(int number, long status, const std::string& why, int64_t now)
	{
		if (!number) return;
		const bool yes = status >= 200 && status < 300, none = !status || status == 429 || status >= 500;
		if (number == pending.number)
		{
			pending.number = 0;
			if (yes) { pending.accepted = true; pending.checkAt = now + LISTED; }
			else if (none) { pending.unknown = true; pending.tries++; open(); }
			else
			{
				// It may have been played all the same, by an earlier try nobody heard of: the list will tell
				pending.refused = true;
				words = why;
				pending.checkAt = now + (pending.tries ? LISTED : 1500);
			}
		}
		else if (number == talk.number)
		{
			if (yes) { talk = {}; return; }
			// (the seconds that are told are rounded; if they're back, that's told too)
			if (talk.kind == Command::Claim && !none && goneBy) goneBy = now + 1000;
			words = why;
			unsaid(none ? Notice::Lost : Notice::Refused);
		}
		else if (number == asked.number)
		{
			if (yes) asked.checkAt = now + LISTED;	// (it says so even when it has done nothing)
			else if (none) { if (!asked.failed) open(); asked.failed = true; }
			else { asked = {}; words = why; say = Notice::Refused; }
		}
	}

	void Session::tick(int64_t now)
	{
		if (pending.checkAt && now >= pending.checkAt)
		{
			pending.checkAt = 0;
			if (pending.refused) { pending = {}; say = Notice::Refused; }
			else open();	// accepted, but not in the list: a line may have been lost
		}
		if (syncAt && now >= syncAt) { syncAt = 0; syncs++; open(); }
		if (pending.sendAt && live && now >= pending.sendAt)
		{
			pending.sendAt = 0;
			pending.unknown = false;
			pending.number = ++numbers;
			out.push_back({Command::Move, pending.uci, pending.number});
		}
		if (asked.checkAt && now >= asked.checkAt) asked = {};
	}

	int64_t Session::nextTick() const
	{
		int64_t t = 0;
		for (const int64_t i : {pending.checkAt, live ? pending.sendAt : 0, asked.checkAt, syncAt})
			if (i && (!t || i < t)) t = i;
		return t;
	}

	std::vector<Session::Command> Session::commands() { return std::exchange(out, {}); }

	bool Session::play(const std::string& uci, int64_t)
	{
		if (!canPlay()) return false;
		ahead = pos;
		if (!ahead.play(uci)) return false;
		pending = {};
		pending.uci = uci;
		pending.plies = pos.plies();
		pending.number = ++numbers;
		out.push_back({Command::Move, uci, pending.number});
		return true;
	}

	bool Session::takeBack(int64_t)
	{
		if (!canTakeBack()) return false;
		asked = {};
		asked.number = ++numbers;
		out.push_back({Command::TakeBack, "", asked.number});
		return true;
	}

	bool Session::resign(int64_t)
	{
		if (!canResign()) return false;
		asked = {};
		asked.number = ++numbers;
		out.push_back({canAbort() ? Command::Abort : Command::Resign, "", asked.number});
		return true;
	}

	bool Session::tell(Command::Kind k)
	{
		talk = {};
		talk.number = ++numbers;
		talk.kind = k;
		out.push_back({k, "", talk.number});
		return true;
	}

	bool Session::offerDraw(int64_t)
	{
		if (!canOffer()) return false;
		tell(Command::Draw);
		talk.before = std::exchange(offeredAt, (int)pos.plies());
		return true;
	}

	bool Session::answerDraw(bool yes, int64_t)
	{
		if (!canAnswerDraw()) return false;
		hushDraw = true;
		tell(yes ? Command::Draw : Command::NoDraw);
		return talk.reply = true;
	}

	bool Session::answerBack(bool yes, int64_t)
	{
		if (!canAnswerBack()) return false;
		hushBack = true;
		if (!yes) return tell(Command::NoBack);
		// (the position is about to be another one: no move goes till it is)
		asked = {};
		asked.number = ++numbers;
		asked.yes = true;
		out.push_back({Command::TakeBack, "", asked.number});
		return true;
	}

	bool Session::claim(int64_t now) { return canClaim(now) && tell(Command::Claim); }
}
