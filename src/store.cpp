#include "store.h"
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <fstream>
#include <unistd.h>

namespace app
{
	// the card has no journal: a new name, or one that's gone, is only safe once its folder is written too
	static void syncFolderOf(const std::string& path)
	{
		const int fd = open(path.substr(0, path.rfind('/') + 1).c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		if (fd < 0) return;
		fsync(fd);
		close(fd);
	}

	bool removeWhole(const std::string& path)
	{
		if (unlink(path.c_str()) != 0) return errno == ENOENT;
		syncFolderOf(path);
		return true;
	}

	bool writeWhole(const std::string& path, const std::string& text, int mode)
	{
		std::string tmp = path + ".new";
		int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
		if (fd < 0) return false;
		size_t done = 0;
		while (done < text.size())
		{
			ssize_t n = write(fd, text.data() + done, text.size() - done);
			if (n <= 0) break;
			done += n;
		}
		bool ok = done == text.size() && fsync(fd) == 0;
		close(fd);
		if (ok) ok = rename(tmp.c_str(), path.c_str()) == 0;
		if (ok) syncFolderOf(path);
		else unlink(tmp.c_str());
		return ok;
	}

	void Store::load(const std::string& d)
	{
		dir = d;
		std::ifstream in(dir + "/settings.conf");
		for (std::string l; std::getline(in, l);)
		{
			if (!l.empty() && l.back() == '\r') l.pop_back();
			const size_t eq = l.find('=');
			if (eq == std::string::npos) continue;
			const std::string k = l.substr(0, eq), v = l.substr(eq + 1);
			if (k == "text") set.text = v;
			else if (k == "sounds") set.sounds = v == "on" || v == "quiet" || v == "off" ? v : "";
			else if (k == "updates") set.updates = v != "off";
			else if (k == "theme") set.light = v == "light";
			else if (k == "board" && v.size() == 1 && v[0] >= '0' && v[0] <= '5') set.board = v[0] - '0';
			else if (k == "pieces" && v.size() == 1 && v[0] >= '0' && v[0] <= '3') set.pieces = v[0] - '0';
			else if (k == "confirm") set.confirm = v == "on";
			else if (k == "turns") set.turns = v == "on";
			else if (k == "tv") set.tv = v;
			else if (k == "seek" && v.size() == 3 && v[0] >= '0' && v[0] <= '3' && v[1] == ',') { set.seekTime = v[0] - '0'; set.seekRated = v[2] == '1'; }
			else if (k == "rated") set.rated = v != "off";
			else if (k == "puzzle" && (v.size() == 3 || v.size() == 4) && v[1] == ',')
			{
				const int level = v[0] - '0', theme = v.size() == 3 ? v[2] - '0' : v[2] == '1' ? 10 + v[3] - '0' : -1;
				if (level >= 0 && level <= 4 && theme >= 0 && theme <= 11) { set.puzzleLevel = level; set.puzzleTheme = theme; }
			}
			else if (k == "ai" && v.size() == 5 && v[1] == ',' && v[3] == ',')
			{
				const int level = v[0] - '0', time = v[2] - '0', color = v[4] - '0';
				if (level >= 1 && level <= 8 && time >= 0 && time <= 2 && color >= 0 && color <= 2) { set.aiLevel = level; set.aiTime = time; set.aiColor = color; }
			}
		}
	}

	void Store::save() const
	{
		writeWhole(dir + "/settings.conf", "text=" + set.text + "\ntheme=" + (set.light ? "light" : "dark") + "\nboard=" + std::to_string(set.board) + "\npieces=" + std::to_string(set.pieces) + "\nconfirm=" + (set.confirm ? "on" : "off") + "\nturns=" + (set.turns ? "on" : "off") + "\nsounds=" + set.sounds + "\nupdates=" + (set.updates ? "on" : "off") + "\ntv=" + set.tv
			+ "\nai=" + std::to_string(set.aiLevel) + "," + std::to_string(set.aiTime) + "," + std::to_string(set.aiColor)
			+ "\nseek=" + std::to_string(set.seekTime) + "," + (set.seekRated ? "1" : "0")
			+ "\npuzzle=" + std::to_string(set.puzzleLevel) + "," + std::to_string(set.puzzleTheme) + "\nrated=" + (set.rated ? "on" : "off") + "\n");
	}
}
