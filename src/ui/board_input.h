#pragma once
#include "chess/rules.h"
#include "input.h"
#include "touch.h"
#include <string>
#include <vector>

namespace app
{
	// A finger or the d-pad on a board of 480x480 units at (0, 0), turned into a move. Knows nothing of whose game it is or what
	// becomes of the move. A tap picks a piece up and puts it down, or it's dragged; a pawn's promotion is asked for on the board.
	class BoardInput
	{
	public:
		static constexpr int CELL = 60, SIZE = CELL * 8;
		// The position as it is now; canMove: the side to move is to be moved here. What's under way goes on if it still can.
		void show(const Position& p, bool canMove);
		void turn(bool blackBelow);
		void cancel();	// lets go of everything
		void point(int square) { cancel(); if (mine(square)) pick(square); }	// picks it up for the player
		bool pointer(Pointer::Kind k, int x, int y);	// true: the board looks different
		bool press(Button b);	// the d-pad, A and B; true: it was for the board
		bool dropped() { const bool d = drop; drop = false; return d; }	// it was carried there by a finger, told once
		std::string take() { return std::move(move); }	// a legal move that was made here, once; "": none

		// what's to be drawn
		bool blackBelow() const { return black; }
		int selected() const { return picked; }
		const std::vector<Target>& targets() const { return to; }
		int cursor() const { return cur; }	// -1: the d-pad isn't being used
		bool dragging() const { return drag; }
		int dragX() const { return x; }
		int dragY() const { return y; }
		int over() const { return drag ? squareAt(x, y) : -1; }	// the square under the finger
		bool asking() const { return promoteTo >= 0; }	// for a promotion's piece
		int askedSquare(int i) const;	// where the i-th of the four to choose from is shown
		char askedPiece(int i) const { return "qrbn"[i]; }
		int askedChosen() const { return choice; }	// by the d-pad; -1: it isn't used
		int column(int square) const { return black ? 7 - square % 8 : square % 8; }
		int row(int square) const { return black ? square / 8 : 7 - square / 8; }

	private:
		int squareAt(int x, int y) const;	// -1: outside
		bool mine(int square) const;
		const Target* target(int square) const;
		void pick(int square);
		void tap(int square);
		void go(int square);	// the picked piece, there
		void choose(int i);
		Position pos;
		bool canMove = false, black = false, drag = false, drop = false;
		int picked = -1, cur = -1, down = -1, downX = 0, downY = 0, x = 0, y = 0;
		int promoteTo = -1, choice = -1;
		std::vector<Target> to;
		std::string move;
	};
}
