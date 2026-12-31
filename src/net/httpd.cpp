#include "net/httpd.h"
#include <cctype>

namespace app
{
	std::string WebReply::bytes(bool head) const
	{
		const char* why = status == 200 ? "OK" : status == 303 ? "See Other" : status == 404 ? "Not Found" : status == 405 ? "Method Not Allowed" : "Bad Request";
		std::string s = "HTTP/1.1 " + std::to_string(status) + " " + why + "\r\n";
		if (!location.empty()) s += "Location: " + location + "\r\n";
		if (status == 405) s += "Allow: GET, HEAD\r\n";
		// the address holds a secret: it's kept nowhere and told to nobody, and the page loads nothing and runs nothing
		s += "Content-Type: text/html; charset=utf-8\r\nContent-Length: " + std::to_string(body.size()) + "\r\nConnection: close\r\nCache-Control: no-store\r\n"
			"Referrer-Policy: no-referrer\r\nX-Content-Type-Options: nosniff\r\n"
			"Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; base-uri 'none'; frame-ancestors 'none'\r\n\r\n";
		return head ? s : s + body;
	}

	static int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
	static bool decode(std::string_view s, std::string& out)
	{
		for (size_t i = 0; i < s.size(); i++)
		{
			if (s[i] == '+') { out += ' '; continue; }
			if (s[i] != '%') { out += s[i]; continue; }
			if (i + 2 >= s.size() || digit(s[i + 1]) < 0 || digit(s[i + 2]) < 0) return false;
			const char c = (char)(digit(s[i + 1]) * 16 + digit(s[i + 2]));
			if (!c) return false;
			out += c;
			i += 2;
		}
		return true;
	}

	bool readQuery(std::string_view s, std::map<std::string, std::string>& out)
	{
		while (!s.empty())
		{
			const size_t end = std::min(s.find('&'), s.size());
			const std::string_view one = s.substr(0, end);
			s.remove_prefix(std::min(end + 1, s.size()));
			if (one.empty()) continue;
			const size_t eq = std::min(one.find('='), one.size());
			std::string name, value;
			if (!decode(one.substr(0, eq), name) || !decode(one.substr(std::min(eq + 1, one.size())), value)) return false;
			if (!out.emplace(std::move(name), std::move(value)).second) return false;
		}
		return true;
	}

	std::string urlEncode(std::string_view s)
	{
		std::string o;
		for (unsigned char c : s)
			if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
			else { o += '%'; o += "0123456789ABCDEF"[c >> 4]; o += "0123456789ABCDEF"[c & 15]; }
		return o;
	}

	std::string htmlText(const std::string& s)
	{
		std::string o;
		for (char c : s)
			if (c == '&') o += "&amp;";
			else if (c == '<') o += "&lt;";
			else if (c == '>') o += "&gt;";
			else if (c == '"') o += "&quot;";
			else if (c == '\'') o += "&#39;";
			else o += c;
		return o;
	}

	WebReader::State WebReader::read(size_t end)
	{
		const size_t eol = head.find("\r\n"), a = head.find(' '), b = a == std::string::npos ? a : head.find(' ', a + 1);
		if (b == std::string::npos || b > eol || head.compare(b + 1, 7, "HTTP/1.") != 0) return fail(400);
		req.method = head.substr(0, a);
		if (req.method != "GET" && req.method != "HEAD") return fail(405);
		const std::string target = head.substr(a + 1, b - a - 1);
		if (target.empty() || target[0] != '/') return fail(400);
		const size_t q = target.find('?');
		req.path = target.substr(0, q);
		if (q != std::string::npos && !readQuery(std::string_view(target).substr(q + 1), req.query)) return fail(400);
		for (size_t p = eol + 2; p < end;)
		{
			const size_t e = head.find("\r\n", p), colon = head.find(':', p);
			if (colon == std::string::npos || colon > e) return fail(400);
			std::string key = head.substr(p, colon - p);
			for (char& c : key) c = (char)tolower((unsigned char)c);
			size_t from = colon + 1, to = e;
			while (from < to && (head[from] == ' ' || head[from] == '\t')) from++;
			while (to > from && (head[to - 1] == ' ' || head[to - 1] == '\t')) to--;
			p = e + 2;
			const std::string value = head.substr(from, to - from);
			if (key == "host")
			{
				if (!req.host.empty()) return fail(400);
				req.host = value;
			}
			else if (key == "transfer-encoding" || (key == "content-length" && value != "0")) return fail(400);
		}
		return st = Done;
	}

	WebReader::State WebReader::feed(const char* p, size_t n)
	{
		if (st != More) return st;
		const size_t from = head.size() < 3 ? 0 : head.size() - 3;
		head.append(p, n);
		// a browser that tries https first begins with something that's no letter: answered at once, so that it tries again without
		if (!head.empty() && (head[0] < 'A' || head[0] > 'Z')) return fail(400);
		const size_t end = head.find("\r\n\r\n", from);
		if (end == std::string::npos) return head.size() > MOST ? fail(400) : st;
		return end > MOST ? fail(400) : read(end);
	}
}
