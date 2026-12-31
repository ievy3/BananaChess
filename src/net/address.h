#pragma once
#include <string>

namespace app
{
	std::string localAddress();	// the handheld's own on the Wi-Fi, "192.168.0.10"; "": it has none now
	bool clockWaiting();	// BananaOS hasn't set its clock from the net yet since it was switched on, so certificates can look wrong
}
