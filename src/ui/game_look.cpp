#include "ui/game_look.h"
#include "lang.h"
#include "theme.h"
#include "ui/tiles.h"
#include <algorithm>

namespace app
{
	void drawSide(Panel& p, const Pieces& pieces, int x, int y, int r, bool white)
	{
		// (each on the wood that shows it best)
		p.disc(x, y, r, white ? board::DARK : board::LIGHT);
		p.ring(x - r, y - r, 2 * r, 2 * r, r, 2, white ? board::PAPER : board::EDGE);
		const int s = r * 17 / 10;
		pieces.draw(p, white ? 'K' : 'k', x - s / 2, y - s / 2 - r / 12, s);
	}

	std::string takenBy(bool white, const Placement& b)
	{
		static const char KINDS[] = "qrbnp";
		static const int FULL[] = {1, 2, 2, 2, 8};
		int left[5] = {}, more = 0;
		std::string out;
		for (const char c : b.at)
			for (int k = 0; k < 5; k++) left[k] += c == (white ? KINDS[k] : (char)(KINDS[k] - 'a' + 'A'));
		// (a second queen was a pawn)
		for (int k = 0; k < 4; k++) more += std::max(0, left[k] - FULL[k]);
		left[4] += more;
		for (int k = 0; k < 5; k++) out.append((size_t)std::max(0, FULL[k] - left[k]), white ? KINDS[k] : (char)(KINDS[k] - 'a' + 'A'));
		return out;
	}

	static void ground(Panel& p, int x, int y, int w, int h, bool turn)
	{
		if (!turn) { drawCard(p, x, y, w, h); return; }
		p.shadow(x, y + 3, w, h, 14, 12, theme.shade);
		p.round(x, y, w, h, 14, theme.accent, theme.accentLow);
	}

	void drawBand(Panel& p, const Pieces& pieces, int y, const Side& s)
	{
		const SDL_Color ink = s.turn ? theme.onAccent : theme.ink;
		ground(p, 8, y + 6, 624, 64, s.turn);
		drawSide(p, pieces, 42, y + 38, 24, s.white);
		const int room = s.clock ? 190 : 230, w = 624 - 72 - room;
		const bool two = !s.taken.empty() || s.ahead > 0;
		p.label(78, y + (two ? 8 : 20), s.name, 22, w, ink, true);
		if (two)
		{
			int n = (int)s.taken.size(), at = 78;
			if (n)
			{
				// (some are black, some white: on a ground that shows both)
				int wide = 20;
				for (int i = 1; i < n; i++) wide += s.taken[i] == s.taken[i - 1] ? 10 : 16;
				p.round(78, y + 42, wide + 12, 23, 11, board::DARK);
				at = 84;
				for (int i = 0; i < n; i++)
				{
					if (i) at += s.taken[i] == s.taken[i - 1] ? 10 : 16;
					pieces.draw(p, s.taken[i], at, y + 43, 20);
				}
				at += 34;
			}
			if (s.ahead > 0) p.text(at, y + 42, "+" + std::to_string(s.ahead), 15, ink, true);
		}
		if (s.say.empty()) return;
		const SDL_Color c = s.won ? theme.accent : s.low && !s.turn ? theme.warn : ink;
		if (s.clock)
		{
			p.round(632 - room + 6, y + 12, room - 14, 52, 10, fade(s.turn ? theme.onAccent : theme.ink, 26));
			p.label(632 - room + 12, y + 6, s.say, 40, room - 26, c, true, 0);
			if (s.low) p.fill(632 - room + 40, y + 59, room - 82, 3, c);
		}
		else p.label(632 - room, y + 24, s.say, 19, room - 20, c, true, 1);
	}

	void drawSeat(Panel& p, const Pieces& pieces, int y, const Side& s)
	{
		const SDL_Color ink = s.turn ? theme.onAccent : theme.ink;
		ground(p, 486, y, 148, 72, s.turn);
		if (s.say.empty())
		{
			drawSide(p, pieces, 512, y + 36, 18, s.white);
			p.label(538, y + 23, s.name, 17, 90, ink, true);
			return;
		}
		drawSide(p, pieces, 503, y + 18, 11, s.white);
		p.label(520, y + 7, s.name, 14, 108, ink, true);
		if (s.clock)
		{
			const SDL_Color c = s.low && !s.turn ? theme.warn : ink;
			p.label(492, y + 23, s.say, 31, 136, c, true, 0);
			if (s.low) p.fill(516, y + 66, 88, 3, c);
		}
		else p.label(492, y + 37, s.say, 16, 136, s.turn ? theme.onAccent : theme.dim, false, 0);
	}

	void drawMoves(Panel& p, const std::vector<std::string>& san, size_t ply)
	{
		// two to a line; the one that's shown on its own ground, always in sight
		drawCard(p, 8, 82, 388, 316);
		const int lines = ((int)san.size() + 1) / 2, now = ply ? ((int)ply - 1) / 2 : 0;
		const int first = std::clamp(now - 5, 0, std::max(0, lines - 8));
		for (int i = first; i < std::min(lines, first + 8); i++)
		{
			const int y = 86 + (i - first) * 38;
			if (i % 2) p.round(14, y + 1, 376, 37, 8, fade(theme.ink, 9));
			p.label(16, y + 8, std::to_string(i + 1), 15, 42, theme.dim, false, 1);
			for (int s = 0; s < 2 && i * 2 + s < (int)san.size(); s++)
			{
				const int x = 74 + s * 158;
				const bool here = i * 2 + s + 1 == (int)ply;
				if (here) p.round(x, y + 2, 150, 35, 9, theme.accent, theme.accentLow);
				p.label(x + 14, y + 5, san[i * 2 + s], 19, 124, here ? theme.onAccent : theme.ink, here);
			}
		}
		if (san.empty())
		{
			p.icon(Icon::Board, 180, 178, 44, theme.faint);
			p.label(20, 232, tr("White begins"), 19, 364, theme.dim, false, 0);
		}
		drawCard(p, 404, 82, 228, 316);
	}

	void drawKeys(Panel& p)
	{
		drawHint(p, 418, 338, tr("L/R  Look back"), 15, 202);
		drawHint(p, 418, 367, tr("Start  Menu"), 15, 202);
	}

	void say(Panel& p, int& y, const std::string& s, int size, SDL_Color c, bool bold)
	{
		for (auto& l : p.wrap(s, size, 202, 5, bold)) { p.text(418, y, l, size, c, bold); y += size * 3 / 2; }
		y += 8;
	}
}
