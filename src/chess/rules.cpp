#include "chess/rules.h"
#ifndef APP_TEST_HOOKS
#define NDEBUG	// (the library checks itself in the tests; a player's app never ends for it)
#endif
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#include "chess.hpp"
#pragma GCC diagnostic pop

namespace app
{
	using namespace chess;

	struct Position::Rules { Board board; };

	namespace
	{
		const Move NONE(Move::NO_MOVE);

		// (inside the library castling is the king taking its own rook)
		int lands(const Move& m)
		{
			if (m.typeOf() != Move::CASTLING) return m.to().index();
			return Square::castling_king_square(m.to() > m.from(), m.from().rank() == Rank::RANK_1 ? Color::WHITE : Color::BLACK).index();
		}

		char promotes(const Move& m)
		{
			if (m.typeOf() != Move::PROMOTION) return 0;
			const PieceType t = m.promotionType();
			return t == PieceType::QUEEN ? 'q' : t == PieceType::ROOK ? 'r' : t == PieceType::BISHOP ? 'b' : 'n';
		}

		// The library's own reader isn't used: it takes some texts that are no moves for moves, and reads outside its board for
		// others. A move is one of the legal ones or none.
		Move find(const Board& b, int from, int to, char promotion)
		{
			Movelist all;
			movegen::legalmoves(all, b);
			Move castles = NONE;
			for (const Move& m : all)
			{
				if (m.from().index() != from || promotes(m) != promotion) continue;
				if (m.to().index() == to) return m;
				if (lands(m) == to) castles = m;
			}
			return castles;
		}
	}

	std::optional<Position> Position::from(std::string_view fen, std::string_view moves)
	{
		if (fen == "startpos") fen = START_FEN;
		if (fen.size() > 128 || !readFen(fen)) return {};
		auto r = std::make_shared<Rules>();
		Board& b = r->board;
		if (!b.setFen(fen)) return {};
		// (the library takes these, and then goes astray)
		if (b.pieces(PieceType::KING, Color::WHITE).count() != 1 || b.pieces(PieceType::KING, Color::BLACK).count() != 1) return {};
		if (b.us(Color::WHITE).count() > 16 || b.us(Color::BLACK).count() > 16) return {};
		if (b.isAttacked(b.kingSq(~b.sideToMove()), b.sideToMove())) return {};
		if ((b.pieces(PieceType::PAWN) & (Bitboard(Rank::RANK_1) | Bitboard(Rank::RANK_8)))) return {};
		if (const Square ep = b.enpassantSq(); ep.is_valid() && ep != Square::NO_SQ)
			if (b.at(ep) != Piece::NONE || b.at(ep.ep_square()) != Piece(PieceType::PAWN, ~b.sideToMove())) return {};
		Position p{std::string(fen), r};
		for (size_t i = 0; i < moves.size();)
		{
			const size_t end = std::min(moves.find(' ', i), moves.size());
			if (end > i && !p.push(*r, moves.substr(i, end - i))) return {};
			i = end + 1;
		}
		return p;
	}

	Position::Position() : Position(*from(START_FEN, "")) {}

	Position::Position(std::string fen, std::shared_ptr<const Rules> r) : rules(std::move(r)), start(std::move(fen)) { look(*rules, {}); }

	void Position::look(const Rules& r, LastMove last)
	{
		const Board& b = r.board;
		Moment m;
		static const struct { PieceType type; int worth; } WORTH[] = {{PieceType::PAWN, 1}, {PieceType::KNIGHT, 3}, {PieceType::BISHOP, 3}, {PieceType::ROOK, 5}, {PieceType::QUEEN, 9}};
		for (int i = 0; i < 64; i++)
			if (const Piece p = b.at(Square(i)); p != Piece::NONE) m.board.at[i] = std::string(p)[0];
		for (auto& w : WORTH) m.material += w.worth * (b.pieces(w.type, Color::WHITE).count() - b.pieces(w.type, Color::BLACK).count());
		m.board.whiteToMove = b.sideToMove() == Color::WHITE;
		m.board.plies = (int)ucis.size();
		m.last = last;
		if (b.inCheck()) m.check = b.kingSq(b.sideToMove()).index();
		seen.push_back(m);
	}

	bool Position::push(Rules& r, std::string_view u)
	{
		if (u.size() != 4 && u.size() != 5) return false;
		const int from = squareAt(u.substr(0, 2)), to = squareAt(u.substr(2, 2));
		const char promotion = u.size() == 5 ? u[4] : 0;
		if (from < 0 || to < 0 || (u.size() == 5 && !promotion)) return false;
		const Move m = find(r.board, from, to, promotion);
		if (m == NONE) return false;
		sans.push_back(uci::moveToSan(r.board, m));	// (before it's made)
		ucis.push_back(uci::moveToUci(m));
		r.board.makeMove<true>(m);
		look(r, {from, lands(m)});
		return true;
	}

	bool Position::play(std::string_view u)
	{
		auto next = std::make_shared<Rules>(*rules);
		if (!push(*next, u)) return false;
		rules = std::move(next);
		return true;
	}

	std::vector<Target> Position::targets(int from) const
	{
		std::vector<Target> out;
		if (from < 0 || from > 63) return out;
		const Board& b = rules->board;
		Movelist all;
		movegen::legalmoves(all, b);
		auto add = [&](int to, const Move& m) {
			for (auto& t : out) if (t.square == to) return;	// (a promotion is there four times)
			out.push_back({to, b.isCapture(m), m.typeOf() == Move::PROMOTION});
		};
		for (const Move& m : all)
		{
			if (m.from().index() != from) continue;
			add(lands(m), m);
			if (m.typeOf() == Move::CASTLING) add(m.to().index(), m);
		}
		return out;
	}

	std::string Position::uci(int from, int to, char promotion) const
	{
		const Move m = find(rules->board, from, to, promotion);
		return m == NONE ? "" : uci::moveToUci(m);
	}

	std::string Position::moves() const
	{
		std::string s;
		for (auto& u : ucis) s += (s.empty() ? "" : " ") + u;
		return s;
	}

	Position Position::before() const
	{
		const std::string all = moves();
		const size_t cut = all.rfind(' ');
		return *from(start, cut == all.npos ? "" : std::string_view(all).substr(0, cut));
	}

	Ending Position::ending() const
	{
		// (whether there's a move comes first: a mate on the last move that counts is a mate)
		const Board& b = rules->board;
		Movelist all;
		movegen::legalmoves(all, b);
		if (all.empty()) return b.inCheck() ? Ending::Checkmate : Ending::Stalemate;
		if (b.isInsufficientMaterial()) return Ending::Material;
		return b.halfMoveClock() >= 150 ? Ending::Moves75 : Ending::None;
	}

	bool Position::canClaimDraw() const { return ending() == Ending::None && (rules->board.halfMoveClock() >= 100 || rules->board.isRepetition(2)); }
}
