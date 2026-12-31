#pragma once
#include "lichess/events.h"
#include <set>
#include <string>
#include <vector>

namespace app
{
	// The account's games that aren't over, as its event stream tells them. That tells all of them again with every connection,
	// but never says that these were all: what hasn't come a little later is over.
	class Games
	{
	public:
		static constexpr int ALL = 4000;	// ms after a connection was opened, when the list is whole
		void open(int connection, int64_t now);	// said before each line and as often as one likes
		void anew() { seen = 0; }	// connections are counted from 1 again
		bool take(const AccountEvent& e);	// true: something changed
		bool tick(int64_t now);	// the same
		int64_t nextTick() const { return wholeAt; }	// 0: nothing to wait for
		void put(const Playing& g);	// known from elsewhere
		bool remove(const std::string& id);
		void clear() { all.clear(); done.clear(); seen = 0; wholeAt = 0; }
		const Playing* find(const std::string& id) const;
		std::vector<Playing> list() const;	// the ones that can be gone on with. With a clock first, then ours to move

	private:
		struct Entry { Playing game; bool old = false; };
		std::vector<Entry> all;
		std::set<std::string> done;	// they're over: nothing brings them back
		int seen = 0;
		int64_t wholeAt = 0;
	};
}
