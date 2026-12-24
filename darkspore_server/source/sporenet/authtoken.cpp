
// Include
#include "authtoken.h"

#include <format>
#include <random>

// SporeNet
namespace SporeNet {
	std::string MakeAuthToken() {
		// The system's own source: the game's dice (utils::random) could be worked out from a few rolls.
		std::random_device source;
		std::string token;
		for (int i = 0; i < 4; ++i) {
			token += std::format("{:08x}", static_cast<uint32_t>(source()));
		}
		return token;
	}
}
