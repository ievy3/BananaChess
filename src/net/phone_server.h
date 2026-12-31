#pragma once
#include "net/httpd.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace app
{
	// Takes the phone's requests on the Wi-Fi while the sign-in page is open (after Banana Air's, MIT). Its sockets never
	// wait, so poll() runs in the main loop. One address and port from open() to close(): Lichess sends the phone back there.
	class PhoneServer
	{
	public:
		PhoneServer() = default;
		~PhoneServer() { close(); }
		PhoneServer(const PhoneServer&) = delete;
		PhoneServer& operator=(const PhoneServer&) = delete;
		bool open(const std::string& address);	// on that address only
		void close();
		bool isOpen() const { return fd >= 0; }
		const std::string& host() const { return at; }	// "192.168.0.10:8090"
		typedef std::function<WebReply(const WebRequest&)> Answer;
		void poll(int64_t now, const Answer& answer);

	private:
		struct Conn
		{
			int fd = -1;
			WebReader in;
			std::string out;
			size_t sent = 0;
			bool replied = false, closing = false;
			int64_t born = 0, last = 0;
		};
		bool serve(Conn& c, int64_t now, const Answer& answer);	// false: it's over
		std::vector<std::unique_ptr<Conn>> conns;
		int fd = -1;
		std::string at;
	};
}
