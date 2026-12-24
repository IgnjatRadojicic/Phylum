
#ifndef _SPORENET_AUTHTOKEN_HEADER
#define _SPORENET_AUTHTOKEN_HEADER

// Include
#include <string>

// SporeNet
namespace SporeNet {
	// Tells the web server which signed-in player asks. Whoever has it is that player, so it cannot be guessed.
	std::string MakeAuthToken();
}

#endif
