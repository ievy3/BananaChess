#pragma once
#include <map>
#include <string>
#include <string_view>

namespace app
{
	// As much of HTTP as the phone's sign-in page needs (after Banana Air's, MIT). Knows no sockets: bytes in, bytes out.
	struct WebRequest
	{
		std::string method, path, host;	// path: without what comes after ?
		std::map<std::string, std::string> query;
	};
	struct WebReply
	{
		int status = 200;
		std::string body, location;	// location: go there instead
		std::string bytes(bool head) const;
	};

	class WebReader
	{
	public:
		static constexpr size_t MOST = 16 << 10;	// GET and HEAD alone, so a head is all there is
		enum State { More, Done, Failed };
		State feed(const char* p, size_t n);
		int error() const { return err; }	// the status to refuse it with
		const WebRequest& request() const { return req; }

	private:
		State fail(int status) { err = status; return st = Failed; }
		State read(size_t end);
		WebRequest req;
		std::string head;
		State st = More;
		int err = 0;
	};

	// "a=1&b=%20": false where a %XX is broken, or a name is there twice
	bool readQuery(std::string_view s, std::map<std::string, std::string>& out);
	std::string urlEncode(std::string_view s);
	std::string htmlText(const std::string& s);
}
