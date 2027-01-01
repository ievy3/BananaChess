#pragma once
#include <SDL.h>

namespace app
{
	// The colours the app draws with: a club room's green felt, or paper by day. The board has its own, the same in both.
	struct Theme
	{
		bool light;
		SDL_Color bg, low;	// the ground, from top to bottom
		SDL_Color card, cardLow, focus;	// what stands on it, from top to bottom; while a finger is on it
		SDL_Color line, shade;	// a card's lit edge; its shadow
		SDL_Color ink, dim, faint;	// text, from strong to weak
		SDL_Color accent, accentLow, onAccent;	// what's on or whose turn it is, and what's written on it
		SDL_Color warn;	// what's wrong; a clock running out
	};
	extern Theme theme;
	void setTheme(bool light);
	SDL_Color mix(SDL_Color a, SDL_Color b, float t);	// 0: a, 1: b
	inline SDL_Color fade(SDL_Color c, int alpha) { c.a = (Uint8)alpha; return c; }

	// the large buttons of the first page, with white written on them in both
	namespace tint
	{
		constexpr SDL_Color BRASS = {170, 98, 30, 255}, SEA = {46, 92, 150, 255}, PLUM = {126, 58, 112, 255}, LEAF = {44, 116, 82, 255}, ROSE = {158, 62, 66, 255};
		constexpr SDL_Color INK = {255, 255, 255, 255}, DIM = {255, 255, 255, 220};
	}

	// A board: its squares, and what is shown on them
	struct BoardColors
	{
		const char* name;
		SDL_Color light, dark;
		SDL_Color lightLast, darkLast;	// the last move's squares
		SDL_Color frame;	// around it
		SDL_Color ink, inkDark;	// the letters and numbers at its edge, on a light and on a dark square
		SDL_Color picked, mark;	// the piece that's picked up, and where it can go
	};
	constexpr int BOARD_COUNT = 6;
	extern const BoardColors BOARDS[BOARD_COUNT];
	extern BoardColors wood;	// the one in use
	void setBoard(int i);

	// the same on each
	namespace board
	{
		constexpr SDL_Color CHECK = {214, 74, 56, 255}, RIGHT = {40, 130, 78, 255};	// a king in check, a puzzle's wrong move; its right one
		constexpr SDL_Color EDGE = {30, 26, 22, 255}, PAPER = {255, 252, 244, 255};	// the d-pad's square, what's to choose from
	}
}
