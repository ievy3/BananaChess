#pragma once
#include "lichess/auth.h"
#include "net/phone_server.h"
#include <optional>

namespace app
{
	// One try at signing in with the phone: a short address of the handheld's own, from which the phone is sent on to Lichess,
	// and to which Lichess sends it back with a code. A new try has new secrets. Main thread only.
	class Login
	{
	public:
		static constexpr int LIMIT = 600000;	// ms: a page closed on the phone tells nobody
		bool open(const std::string& address, int64_t now);
		void close() { web.close(); }
		void poll(int64_t now);	// (closes it after LIMIT)
		bool isOpen() const { return web.isOpen(); }
		std::string url() const;	// what the QR code says; "": it isn't open
		const std::string& address() const { return where; }	// the handheld's, as it was opened with
		bool phoneSeen() const { return seen; }	// it got as far as here
		bool late() const { return tooLate; }
		std::optional<std::string> refusal;	// Lichess sent the phone back without a code
		std::optional<Permit> take();	// the code, once

	private:
		WebReply answer(const WebRequest& r);
		WebReply page(const char* head, const char* text) const;
		PhoneServer web;
		std::string where, secret, verifier, state, code;
		int64_t openedAt = 0;
		bool seen = false, taken = false, tooLate = false;
	};
}
