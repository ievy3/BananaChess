#pragma once
#include <SDL.h>

namespace app
{
	// The colours the app draws with: a club room's green felt, or paper by day. The board's wood is the same in both.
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

	namespace board
	{
		constexpr SDL_Color LIGHT = {238, 220, 188, 255}, DARK = {174, 130, 92, 255};
		constexpr SDL_Color LIGHT_LAST = {224, 205, 104, 255}, DARK_LAST = {188, 158, 56, 255};	// the last move's squares
		constexpr SDL_Color FRAME = {92, 62, 40, 255};	// around it
		constexpr SDL_Color INK = {112, 76, 48, 255}, INK_DARK = {255, 244, 222, 255};	// the letters and numbers at its edge, on a light and on a dark square
		constexpr SDL_Color PICKED = {122, 168, 116, 255}, CHECK = {214, 74, 56, 255};
		constexpr SDL_Color MARK = {30, 78, 44, 215};	// where the picked piece can go
		constexpr SDL_Color EDGE = {30, 26, 22, 255}, PAPER = {255, 252, 244, 255};	// the d-pad's square, what's to choose from
	}
}
