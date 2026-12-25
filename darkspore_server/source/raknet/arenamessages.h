
#ifndef _RAKNET_ARENAMESSAGES_HEADER
#define _RAKNET_ARENAMESSAGES_HEADER

// Include
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// RakNet
namespace RakNet {
	// One player in the lobby and the results of a PvP match.
	struct ArenaPlayerResult {
		struct Round {
			uint32_t kills = 0;
			uint32_t deaths = 0;
			std::array<uint64_t, 3> heroes {}; // Their pictures
			std::array<float, 3> health {};    // Shares, 0 to 1, at the end of the round
			std::array<float, 3> power {};
		};

		uint64_t userId = 0;
		uint32_t avatarId = 0;
		uint8_t team = 0;
		uint32_t kills = 0;
		uint32_t deaths = 0;
		float damageDealt = 0.f;
		float damageTaken = 0.f;
		float healingDealt = 0.f;
		float healingReceived = 0.f;
		std::array<Round, 3> rounds {};
	};

	struct ArenaResults {
		static constexpr size_t mostPlayers = 6; // So many the client has room for, whatever a match allows

		uint32_t winner = 0;      // The team that won the last round, 0 before the first
		uint32_t matchWinner = 0; // 0 until the match is decided. The button that leaves the results needs it.
		std::array<uint32_t, 2> wins {};
		uint32_t seconds = 0;
		std::array<uint32_t, mostPlayers> dna {};
		std::array<ArenaPlayerResult, mostPlayers> players {};
	};

	// What the player's game says of a PvP match (ArenaPlayerMsgs).
	struct ArenaPlayerCommand {
		enum class Kind : uint8_t { InLobby = 0, InResults = 1, ChoseSquad = 2 };

		Kind kind = Kind::InLobby;
		uint32_t squadId = 0;
	};

	// ArenaMessages
	// The bodies of the messages of a PvP match, without the packet's number. Their layout is Darkspin's.
	class ArenaMessages {
		public:
			using Body = std::vector<uint8_t>;

			// ArenaGameMsgs
			static Body GoToLobby();
			static Body GoToResults();
			static Body Leave();
			static Body Countdown(float seconds); // Before the level starts

			// ArenaLobbyMsgs. The lobby shows once the game knows every player.
			static Body Lobby(const ArenaResults& results, bool maySwapSquad);
			// ArenaResultsMsgs
			static Body Results(const ArenaResults& results);

			// Nothing for what the game would never send.
			static std::optional<ArenaPlayerCommand> Read(std::span<const uint8_t> body);
	};
}

#endif
