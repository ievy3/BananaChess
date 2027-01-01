#pragma once
#include "chess/rules.h"
#include <optional>
#include <string>
#include <vector>

namespace app
{
	class Json;
	// A puzzle of Lichess's: a place in a real game where one side has a best move, and what follows from it. Knows what has been
	// tried; the other side's answers are made by whoever shows it, when it's time.
	class Puzzle
	{
	public:
		static std::optional<Puzzle> read(const std::string& json);	// none: not one that can be played
		static std::vector<Puzzle> readAll(const std::string& json);	// several at once; those that can be played
		enum Try { Wrong, Right, Solved };
		Try play(const std::string& uci);	// a legal move of the solver's. A wrong one leaves the position as it is
		bool answers() const { return at % 2 && at < line.size(); }	// it's the other side's turn
		bool answer();	// its move is made
		int piece() const { return solved() || at % 2 ? -1 : squareAt(line[at].substr(0, 2)); }	// where the one stands that's to be moved
		bool show();	// the next move of the solution is made, whoever's it is
		bool solved() const { return at >= line.size(); }
		void again();	// from the beginning
		const Position& position() const { return pos; }	// with the whole game before it
		size_t start() const { return before; }	// how many moves that were
		std::string id;
		int rating = 0;
		long long plays = 0;
		bool white = true;	// the solver's side
		int wrong = 0;	// tries

	private:
		static std::optional<Puzzle> from(const Json& j);
		Position first, pos;
		size_t before = 0, at = 0;	// at: how much of the line has been played
		std::vector<std::string> line;	// the solver's move, the answer, and so on; the last one is the solver's
	};
}
