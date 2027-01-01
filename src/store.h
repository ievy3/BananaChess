#pragma once
#include <string>

namespace app
{
	// What the app remembers, in plain text in its state folder (kept through updates): settings.conf.
	struct Settings
	{
		std::string sounds;	// "on", "quiet", "off"; "": as BananaOS's own menu has them
		bool updates = true;	// a new version is looked for and fetched by itself
		std::string text;	// the app's own language (lang.h): "ko"...; "": the handheld's
		bool light = false;	// the colours: light or dark
		int board = 0;	// the board's: 0..5, theme.h's BOARDS
		int pieces = 0;	// 0..3, ui/pieces.h's PIECES_NAMES
		bool confirm = false;	// a move on the board is asked about before it counts (off: 1 tap of 100 missed on the RG DS)
		bool turns = false;	// two players: the board turns to whoever moves
		std::string tv = "best";	// the channel last watched
		int aiLevel = 3, aiTime = 0, aiColor = 1;	// the last game against the computer: 1..8; no clock, 5+3, 15+10; white, either, black
		int seekTime = 0;	// the last game against a person: 10+0, 10+5, 15+10, 30+0
		bool seekRated = false;
		int puzzleLevel = 2, puzzleTheme = 0;	// the puzzles solved last: 0..4, from very easy on; 0..11, app.h's kinds
		bool rated = true;	// puzzles count for the rating on Lichess, where the sign-in allows it
	};
	class Store
	{
	public:
		void load(const std::string& dir);
		void save() const;
		const std::string& folder() const { return dir; }
		Settings set;

	private:
		std::string dir;
	};
	bool writeWhole(const std::string& path, const std::string& text, int mode = 0644);	// the old file or the new one, never half
	bool removeWhole(const std::string& path);	// true: it's gone, and stays so when the power is cut
}
