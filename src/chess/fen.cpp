#include "chess/fen.h"
#include <cstdlib>
#include <cstring>

namespace app
{
	const char* const START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

	std::optional<Placement> readFen(std::string_view fen)
	{
		Placement p;
		const size_t sp = fen.find(' ');
		int file = 0, rank = 7;
		for (char c : fen.substr(0, sp))
		{
			if (c == '/') { if (file != 8 || rank-- == 0) return {}; file = 0; }
			else if (c >= '1' && c <= '8') { if ((file += c - '0') > 8) return {}; }
			else if (strchr("PNBRQKpnbrqk", c) && c) { if (file > 7) return {}; p.at[rank * 8 + file++] = c; }
			else return {};
		}
		if (file != 8 || rank) return {};
		if (sp == fen.npos) return p;
		const std::string rest(fen.substr(sp + 1));
		if (rest.empty() || (rest[0] != 'w' && rest[0] != 'b')) return {};
		p.whiteToMove = rest[0] == 'w';
		const size_t last = rest.rfind(' ');
		if (last != rest.npos)
		{
			const int full = atoi(rest.c_str() + last + 1);
			if (full > 0 && full < 10000) p.plies = (full - 1) * 2 + !p.whiteToMove;
		}
		return p;
	}

	int squareAt(std::string_view n)
	{
		if (n.size() < 2 || n[0] < 'a' || n[0] > 'h' || n[1] < '1' || n[1] > '8') return -1;
		return (n[1] - '1') * 8 + n[0] - 'a';
	}

	LastMove readLastMove(const Placement& p, std::string_view uci)
	{
		if (uci.size() < 4 || uci.size() > 5) return {};
		LastMove m = {squareAt(uci), squareAt(uci.substr(2))};
		if (m.from < 0 || m.to < 0 || m.from == m.to) return {};
		// a rank's end reached along the back rank, and the king isn't there but where castling puts it
		const int rank = m.from / 8, file = m.to % 8;
		const char king = rank == 0 ? 'K' : 'k';
		if ((rank == 0 || rank == 7) && m.to / 8 == rank && m.from % 8 == 4 && (file == 0 || file == 7))
		{
			const int at = rank * 8 + (file ? 6 : 2);
			if (p.at[at] == king && !p.at[m.from] && !p.at[m.to]) m.to = at;
		}
		return m;
	}
}
