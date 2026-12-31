#pragma once
#include <cstddef>
#include <string>
#include <string_view>

namespace app
{
	// Cuts what arrives in pieces of any size into lines. A blank line is only the server saying it's still there: not given.
	class Lines
	{
	public:
		static constexpr size_t MOST = 1 << 20;
		// false: a line longer than that, which none of these are
		template <class F> bool feed(const char* p, size_t n, F&& line)
		{
			for (const char* end = p + n; p < end;)
			{
				const char* e = p;
				while (e < end && *e != '\n') e++;
				if (held.size() + (e - p) > MOST) return false;
				held.append(p, e - p);
				if (e == end) break;
				if (!held.empty() && held.back() == '\r') held.pop_back();
				if (!held.empty()) line(std::string_view(held));
				held.clear();
				p = e + 1;
			}
			return true;
		}

	private:
		std::string held;
	};
}
