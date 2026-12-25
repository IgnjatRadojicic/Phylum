
// Include
#include "arenamessages.h"

#include <bit>
#include <cmath>
#include <concepts>

// RakNet
namespace RakNet {
	namespace {
		// Low byte first
		template<std::unsigned_integral T>
		void Put(ArenaMessages::Body& body, T value) {
			for (size_t byte = 0; byte < sizeof(T); ++byte) {
				body.push_back(static_cast<uint8_t>(value >> (8 * byte)));
			}
		}

		void Put(ArenaMessages::Body& body, float value) {
			Put(body, std::bit_cast<uint32_t>(value));
		}

		void Put(ArenaMessages::Body& body, const ArenaPlayerResult& player) {
			Put(body, player.userId);
			Put(body, player.avatarId);
			Put(body, player.team);
			Put(body, player.kills);
			Put(body, player.deaths);
			// The client shows these with all their decimals
			for (const float amount : { player.damageDealt, player.damageTaken, player.healingDealt, player.healingReceived }) {
				Put(body, std::round(amount));
			}
			for (const auto& round : player.rounds) {
				Put(body, round.kills);
				Put(body, round.deaths);
				for (const auto hero : round.heroes) { Put(body, hero); }
				for (const auto share : round.health) { Put(body, share); }
				for (const auto share : round.power) { Put(body, share); }
			}
		}

		void Put(ArenaMessages::Body& body, const ArenaResults& results) {
			Put(body, results.winner);
			Put(body, uint32_t { 0 }); // Not known; Darkspin leaves it empty as well
			Put(body, results.wins[0]);
			Put(body, results.wins[1]);
			Put(body, results.seconds);
			for (const auto amount : results.dna) { Put(body, amount); }
			for (const auto& player : results.players) { Put(body, player); }
		}
	}

	ArenaMessages::Body ArenaMessages::GoToLobby() { return { 5, 0 }; }
	ArenaMessages::Body ArenaMessages::GoToResults() { return { 5, 1 }; }
	ArenaMessages::Body ArenaMessages::Leave() { return { 8 }; }

	ArenaMessages::Body ArenaMessages::Countdown(float seconds) {
		Body body { 9 };
		Put(body, seconds);
		return body;
	}

	ArenaMessages::Body ArenaMessages::Lobby(const ArenaResults& results, bool maySwapSquad) {
		Body body { 3, maySwapSquad };
		const bool hasPlayed = results.wins[0] + results.wins[1] != 0;
		Put(body, uint32_t { hasPlayed }); // Whether there are results to look at
		Put(body, results);
		return body;
	}

	ArenaMessages::Body ArenaMessages::Results(const ArenaResults& results) {
		Body body { 4 };
		Put(body, results);
		return body;
	}

	std::optional<ArenaPlayerCommand> ArenaMessages::Read(std::span<const uint8_t> body) {
		using Kind = ArenaPlayerCommand::Kind;
		if (body.size() == 1 && body[0] <= static_cast<uint8_t>(Kind::InResults)) {
			return ArenaPlayerCommand { static_cast<Kind>(body[0]), 0 };
		}
		// The number of the squad comes after a yes
		if (body.size() != 6 || body[0] != static_cast<uint8_t>(Kind::ChoseSquad) || body[1] != 1) {
			return std::nullopt;
		}
		uint32_t squadId = 0;
		for (size_t byte = 0; byte < sizeof(squadId); ++byte) {
			squadId |= uint32_t { body[2 + byte] } << (8 * byte);
		}
		return ArenaPlayerCommand { Kind::ChoseSquad, squadId };
	}
}
