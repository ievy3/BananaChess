#include "ui/board_view.h"
#include "clock.h"
#include "theme.h"
#include <algorithm>

namespace app
{
	Slide::Seen Slide::see(const Placement& b, const LastMove& last, bool still)
	{
		if (any && was.at == b.at) return Nothing;
		Seen what = Nothing;
		// (forwards only: going back in a game, the piece isn't there to be moved. A move taken back leaves fewer)
		if (any && b.plies >= was.plies && last.from >= 0 && last.to >= 0 && was.at[last.from] && !b.at[last.from] && b.at[last.to] && was.at[last.to] != b.at[last.to])
		{
			const auto count = [](const Placement& x) { return std::count_if(x.at.begin(), x.at.end(), [](char c) { return c != 0; }); };
			what = count(b) < count(was) ? Taken : Moved;
			move = last;
			if (!still) begun = bootMs();
		}
		else begun = -1000;
		was = b;
		any = true;
		return what;
	}
	float Slide::at() const
	{
		const float t = std::clamp((bootMs() - begun) / 170.f, 0.f, 1.f);
		return 1 - (1 - t) * (1 - t) * (1 - t);
	}

	void drawFrame(Panel& p, int x, int y, int size)
	{
		p.shadow(x - 10, y - 6, size + 20, size + 20, 12, 18, theme.shade);
		p.round(x - 10, y - 10, size + 20, size + 20, 12, mix(wood.frame, {255, 255, 255, 255}, .1f), mix(wood.frame, {0, 0, 0, 255}, .15f));
		p.ring(x - 10, y - 10, size + 20, size + 20, 12, 1, {255, 255, 255, 40});
	}

	void drawBadge(Panel& p, int x, int y, bool right)
	{
		constexpr int C = BoardInput::CELL, R = 16;
		x = std::clamp(x + C - 6, R + 2, BoardInput::SIZE - R - 2);
		y = std::clamp(y + 6, R + 2, BoardInput::SIZE - R - 2);
		p.disc(x, y, R + 2, board::PAPER);
		p.disc(x, y, R, right ? board::RIGHT : board::CHECK);
		p.icon(right ? Icon::Check : Icon::Close, x - 11, y - 11, 22, board::PAPER);
	}

	namespace
	{
		void draw(Panel& p, const Pieces& pieces, const Placement& b, const BoardLook& l, const BoardInput* in, const Slide* slide)
		{
			auto place = [&](int at, int& x, int& y) {
				x = l.x + (l.blackBelow ? 7 - at % 8 : at % 8) * l.cell;
				y = l.y + (l.blackBelow ? at / 8 : 7 - at / 8) * l.cell;
			};
			const float way = slide ? slide->at() : 1;
			const int moving = way < 1 ? slide->to() : -1;
			for (int at = 0; at < 64; at++)
			{
				int x, y;
				place(at, x, y);
				const int file = at % 8, rank = at / 8;
				const bool light = (file + rank) % 2, last = at == l.last.from || at == l.last.to;
				const bool picked = in && at == in->selected();
				p.fill(x, y, l.cell, l.cell, picked ? wood.picked : last ? (light ? wood.lightLast : wood.darkLast) : light ? wood.light : wood.dark);
				if (at == l.check) p.disc(x + l.cell / 2, y + l.cell / 2, l.cell * 29 / 60, board::CHECK);
				if (l.names && file == (l.blackBelow ? 7 : 0)) p.text(x + 3, y - 1, std::string(1, (char)('1' + rank)), 12, light || last ? wood.ink : wood.inkDark, true);
				if (l.names && rank == (l.blackBelow ? 7 : 0))
				{
					const std::string s(1, (char)('a' + file));
					p.text(x + l.cell - 3 - p.width(s, 12, true), y + l.cell - 18, s, 12, light || last ? wood.ink : wood.inkDark, true);
				}
				if (!(picked && in->dragging()) && at != moving) pieces.draw(p, b.at[at], x, y, l.cell);
			}
			if (moving < 0) return;
			int x0, y0, x, y;
			place(slide->from(), x0, y0);
			place(moving, x, y);
			pieces.draw(p, b.at[moving], x0 + (int)((x - x0) * way), y0 + (int)((y - y0) * way), l.cell);
			p.again = 1;
		}
	}

	void drawBoard(Panel& p, const Pieces& pieces, const Placement& b, const BoardLook& l, const Slide* slide) { draw(p, pieces, b, l, nullptr, slide); }

	void drawPlay(Panel& p, const Pieces& pieces, const Moment& m, const BoardInput& in, const Slide* slide)
	{
		constexpr int C = BoardInput::CELL;
		BoardLook l;
		l.blackBelow = in.blackBelow();
		l.last = m.last;
		l.check = m.check;
		draw(p, pieces, m.board, l, &in, slide);
		if (!in.asking())
			for (auto& t : in.targets())
			{
				const int x = in.column(t.square) * C, y = in.row(t.square) * C;
				if (!t.capture && !m.board.at[t.square]) { p.disc(x + C / 2, y + C / 2, 10, wood.mark); continue; }
				// a capture (or the rook to castle with) by a ring around it
				p.ring(x + 2, y + 2, C - 4, C - 4, C / 2 - 2, 6, wood.mark);
			}
		if (in.cursor() >= 0 && !in.asking())
		{
			const int x = in.column(in.cursor()) * C, y = in.row(in.cursor()) * C;
			p.frame(x, y, C, C, 5, board::EDGE);
			p.frame(x + 5, y + 5, C - 10, C - 10, 2, board::PAPER);
		}
		if (in.asking())
			for (int i = 0; i < 4; i++)
			{
				const int at = in.askedSquare(i), x = in.column(at) * C, y = in.row(at) * C;
				const char c = in.askedPiece(i);
				p.fill(x, y, C, C, i == in.askedChosen() ? wood.picked : board::PAPER);
				p.frame(x, y, C, C, i == in.askedChosen() ? 5 : 2, board::EDGE);
				pieces.draw(p, at / 8 >= 4 ? (char)(c - 'a' + 'A') : c, x, y, C);
			}
		if (in.dragging())
		{
			// where it would go is by the finger, not by the piece: that's lifted out from under it
			if (const int s = in.over(); s >= 0)
			{
				const bool can = std::any_of(in.targets().begin(), in.targets().end(), [&](const Target& t) { return t.square == s; });
				if (can)
				{
					const int x = in.column(s) * C - 8, y = in.row(s) * C - 8;
					p.frame(x, y, C + 16, C + 16, 8, board::EDGE);
					p.frame(x + 2, y + 2, C + 12, C + 12, 4, board::PAPER);
				}
			}
			const int size = C * 13 / 10;
			pieces.draw(p, m.board.at[in.selected()], in.dragX() - size / 2, std::max(0, in.dragY() - 48 - size / 2), size);
		}
	}
}
