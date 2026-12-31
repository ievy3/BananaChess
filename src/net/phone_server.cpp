#include "net/phone_server.h"
#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace app
{
	namespace
	{
		constexpr int PORT = 8090, PORTS = 10;
		constexpr size_t MOST_CONNS = 8;
		constexpr int64_t IDLE = 15000, TOTAL = 60000, CLOSING = 2000;
	}

	bool PhoneServer::open(const std::string& address)
	{
		close();
		sockaddr_in a{};
		a.sin_family = AF_INET;
		if (inet_pton(AF_INET, address.c_str(), &a.sin_addr) != 1) return false;
		for (int i = 0; i <= PORTS && fd < 0; i++)	// (all taken: any free one)
		{
			fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
			if (fd < 0) return false;
			const int one = 1;
			setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
			a.sin_port = htons(i < PORTS ? PORT + i : 0);
			if (bind(fd, (sockaddr*)&a, sizeof a) == 0 && listen(fd, 16) == 0) break;
			::close(fd);
			fd = -1;
		}
		socklen_t n = sizeof a;
		if (fd < 0 || getsockname(fd, (sockaddr*)&a, &n) != 0) { close(); return false; }
		at = address + ":" + std::to_string(ntohs(a.sin_port));
		return true;
	}

	void PhoneServer::close()
	{
		for (auto& c : conns) ::close(c->fd);
		conns.clear();
		if (fd >= 0) ::close(fd);
		fd = -1;
		at.clear();
	}

	bool PhoneServer::serve(Conn& c, int64_t now, const Answer& answer)
	{
		char buf[8192];
		for (int k = 0; k < 8; k++)
		{
			const ssize_t n = recv(c.fd, buf, sizeof buf, 0);
			if (n < 0 && errno == EINTR) continue;
			if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
			if (n <= 0) { if (n < 0 || !c.replied || c.closing) return false; break; }
			if (c.replied) continue;	// what comes after the answer is dropped, but not by closing: some browsers show it only then
			c.last = now;
			const WebReader::State s = c.in.feed(buf, n);
			if (s == WebReader::More) continue;
			WebReply r;
			if (s == WebReader::Done) r = answer(c.in.request());
			else r.status = c.in.error();
			c.out = r.bytes(c.in.request().method == "HEAD");
			c.replied = true;
		}
		while (c.sent < c.out.size())
		{
			const ssize_t n = send(c.fd, c.out.data() + c.sent, c.out.size() - c.sent, MSG_NOSIGNAL);
			if (n < 0 && errno == EINTR) continue;
			if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
			if (n <= 0) return false;
			c.sent += n;
			c.last = now;
		}
		if (c.replied && !c.closing && c.sent == c.out.size())
		{
			// (closed at once, something still on its way here could take the answer with it)
			shutdown(c.fd, SHUT_WR);
			c.closing = true;
			c.last = now;
		}
		return now - c.last < (c.closing ? CLOSING : IDLE) && now - c.born < TOTAL;
	}

	void PhoneServer::poll(int64_t now, const Answer& answer)
	{
		if (fd < 0) return;
		for (int k = 0; k < 8; k++)
		{
			const int s = accept4(fd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
			if (s < 0) break;
			if (conns.size() >= MOST_CONNS)	// the one that has been silent longest makes room: browsers open some they don't use
			{
				auto old = std::min_element(conns.begin(), conns.end(), [](auto& a, auto& b) { return a->last < b->last; });
				::close((*old)->fd);
				conns.erase(old);
			}
			conns.push_back(std::make_unique<Conn>());
			conns.back()->fd = s;
			conns.back()->born = conns.back()->last = now;
		}
		for (size_t i = 0; i < conns.size();)
		{
			if (serve(*conns[i], now, answer)) { i++; continue; }
			::close(conns[i]->fd);
			conns.erase(conns.begin() + i);
		}
	}
}
