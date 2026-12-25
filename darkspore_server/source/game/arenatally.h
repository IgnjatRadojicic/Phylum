
#ifndef _GAME_ARENATALLY_HEADER
#define _GAME_ARENATALLY_HEADER

// Include
#include "raknet/arenamessages.h"

#include <array>
#include <cstdint>

// Game
namespace Game {
	// ArenaTally
	// What each player did in a PvP match, for its lobby and results. Players go by their number in the match; one it does not
	// know is nobody. What a pet does counts for its player.
	class ArenaTally {
		public:
			using Players = std::array<RakNet::ArenaPlayerResult, RakNet::ArenaResults::mostPlayers>;
			using Round = RakNet::ArenaPlayerResult::Round;

			static constexpr uint8_t nobody = 0xFF;

			// Who they are is kept here too: the results still show a player who has left.
			void Introduce(uint8_t player, uint64_t userId, uint32_t avatarId, uint8_t team);

			// `victim` and `healed` are nobody when it was not a hero.
			void Damaged(uint8_t attacker, uint8_t victim, bool isEnemy, float amount);
			void Healed(uint8_t healer, uint8_t healed, float amount);
			void Killed(uint8_t killer, uint8_t victim);

			// What is left of the player's heroes at the end of the round being played.
			void KeepHeroes(uint8_t player, const Round& heroes);
			void EndRound() { ++mRound; }

			// What the match has paid them.
			void Earned(uint8_t player, uint32_t dna);

			const Players& GetPlayers() const { return mPlayers; }
			const auto& GetDNA() const { return mDNA; }

		private:
			RakNet::ArenaPlayerResult* Of(uint8_t player);
			Round* RoundOf(uint8_t player);

		private:
			Players mPlayers {};
			std::array<uint32_t, RakNet::ArenaResults::mostPlayers> mDNA {};
			size_t mRound = 0;
	};
}

#endif
