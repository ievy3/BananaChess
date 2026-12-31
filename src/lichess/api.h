#pragma once
#include "net/http.h"
#include <cstdint>
#include <string>

namespace app
{
	// Short requests to Lichess, for the one worker thread that makes them.
	std::string bearer(const std::string& token);	// the header that says who asks
	bool nap(Http& h, int64_t until);	// false: the app is ending
	// A pause Lichess has asked for is waited out first; a 429 begins one
	HttpResult ask(Http& h, const Request& q);
}
