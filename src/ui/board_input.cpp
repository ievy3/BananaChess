#include "ui/board_input.h"
#include <cctype>
#include <cstdlib>

namespace app
{
	void BoardInput::show(const Position& p, bool can)
	{
		const char held = picked >= 0 ? pos.now().board.at[picked] : 0;
		pos = p;
		canMove = can;
		move.clear();
		// (what's asked for was for the position before)
		promoteTo = choice = -1;
		if (picked >= 0 && canMove && mine(picked) && pos.now().board.at[picked] == held) pick(picked);
		else { pick(-1); drag = false; down = -1; }
	}

	void BoardInput::turn(bool b)
	{
		if (b == black) return;
		black = b;
		drag = false;
		down = -1;
	}

	void BoardInput::cancel()
	{
		pick(-1);
		drag = false;
		down = promoteTo = choice = -1;
	}

	int BoardInput::squareAt(int px, int py) const
	{
		if (px < 0 || py < 0 || px >= SIZE || py >= SIZE) return -1;
		const int c = px / CELL, r = py / CELL;
		return (black ? r : 7 - r) * 8 + (black ? 7 - c : c);
	}

	bool BoardInput::mine(int s) const
	{
		const char c = s < 0 ? 0 : pos.now().board.at[s];
		return c && canMove && !!isupper((unsigned char)c) == pos.whiteToMove();
	}

	const Target* BoardInput::target(int s) const
	{
		for (auto& t : to) if (t.square == s) return &t;
		return nullptr;
	}

	void BoardInput::pick(int s)
	{
		picked = s;
		to = s < 0 ? std::vector<Target>() : pos.targets(s);
	}

	int BoardInput::askedSquare(int i) const { return promoteTo + (promoteTo >= 56 ? -8 : 8) * i; }

	void BoardInput::choose(int i)
	{
		move = pos.uci(picked, promoteTo, askedPiece(i));
		cancel();
	}

	void BoardInput::go(int s)
	{
		drop = false;
		if (target(s)->promotion) { promoteTo = s; choice = cur >= 0 ? 0 : -1; return; }
		move = pos.uci(picked, s);
		cancel();
	}

	void BoardInput::tap(int s)
	{
		if (target(s)) go(s);	// (its own rook too: castling)
		else pick(mine(s) && s != picked ? s : -1);
	}

	bool BoardInput::pointer(Pointer::Kind k, int px, int py)
	{
		const int s = squareAt(px, py);
		if (k == Pointer::Down)
		{
			down = s;
			drag = false;
			downX = px;
			downY = py;
			// (the finger has taken over from the d-pad)
			const bool seen = cur >= 0;
			cur = choice = -1;
			return seen;
		}
		if (down < 0) return false;
		if (k == Pointer::Move)
		{
			x = px;
			y = py;
			if (!drag && !asking() && mine(down) && (std::abs(px - downX) > 12 || std::abs(py - downY) > 12))
			{
				drag = true;
				if (picked != down) pick(down);
			}
			return drag;
		}
		const int from = down;
		const bool dragged = drag;
		down = -1;
		drag = false;
		if (k == Pointer::Cancel) return dragged;
		if (asking())
		{
			if (s != from) return false;
			for (int i = 0; i < 4; i++) if (askedSquare(i) == s) { choose(i); return true; }
			cancel();
			return true;
		}
		if (dragged) { if (target(s)) { go(s); drop = true; } }
		else if (s == from && canMove) tap(s);
		else return false;
		return true;
	}

	bool BoardInput::press(Button b)
	{
		const int dx = b == Button::Left ? -1 : b == Button::Right ? 1 : 0, dy = b == Button::Up ? -1 : b == Button::Down ? 1 : 0;
		if (drag) { drag = false; down = -1; }	// (a button ends what the finger had begun)
		if (asking())
		{
			// the four go down from the top edge, or up from the bottom one
			const int along = row(askedSquare(1)) - row(promoteTo);
			if (dy) choice = choice < 0 ? 0 : (choice + dy * along + 4) % 4;
			else if (b == Button::A) { if (choice < 0) choice = 0; else choose(choice); }
			else if (b == Button::B) cancel();
			else return dx != 0;
			return true;
		}
		if (dx || dy)
		{
			if (cur < 0)	// it comes into sight first: on what's picked, or on the king of whoever moves
			{
				cur = picked;
				for (int i = 0; i < 64 && cur < 0; i++) if (pos.now().board.at[i] == (pos.whiteToMove() ? 'K' : 'k')) cur = i;
				return true;
			}
			const int c = (column(cur) + dx + 8) % 8, r = (row(cur) + dy + 8) % 8;
			cur = squareAt(c * CELL, r * CELL);
			return true;
		}
		if (b == Button::A && canMove)
		{
			if (cur < 0) return press(Button::Up);
			tap(cur);
			return true;
		}
		if (b == Button::B && picked >= 0) { pick(-1); return true; }
		return false;
	}
}
