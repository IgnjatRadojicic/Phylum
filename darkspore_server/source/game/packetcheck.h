
#ifndef _GAME_PACKETCHECK_HEADER
#define _GAME_PACKETCHECK_HEADER

// Include
#include <boost/asio/io_context.hpp>
#include <cstddef>
#include <cstdint>
#include <filesystem>

// Game
namespace Game {
	// PacketCheck
	// Sends this server what no game would: packets that are cut off, mixed up, or name what is not there, on each way that a player
	// has into it (--check-packets). Nothing may crash. It is worth the most in a build that watches the memory (-fsanitize=address,undefined).
	// With TEST_EVERYTHING_UNLOCKED in config.xml its player has all heroes and items, so that there is more to go wrong.
	// The same number of dice rolls the same packets. The report names the last one before a crash.
	class PacketCheck {
		public:
			static void Run(boost::asio::io_context& network, uint16_t webPort, const std::filesystem::path& reportPath, size_t rounds, size_t dice);
	};
}

#endif
