
// Include
#include "arenatally.h"

// Game
namespace Game {
	void ArenaTally::Introduce(uint8_t player, uint64_t userId, uint32_t avatarId, uint8_t team) {
		if (auto* introduced = Of(player)) {
			introduced->userId = userId;
			introduced->avatarId = avatarId;
			introduced->team = team;
		}
	}

	void ArenaTally::Damaged(uint8_t attacker, uint8_t victim, bool isEnemy, float amount) {
		if (auto* player = Of(attacker); player && isEnemy) {
			player->damageDealt += amount;
		}
		if (auto* player = Of(victim)) {
			player->damageTaken += amount;
		}
	}

	void ArenaTally::Healed(uint8_t healer, uint8_t healed, float amount) {
		if (auto* player = Of(healer)) {
			player->healingDealt += amount;
		}
		if (auto* player = Of(healed)) {
			player->healingReceived += amount;
		}
	}

	void ArenaTally::Killed(uint8_t killer, uint8_t victim) {
		auto* fallen = Of(victim);
		if (!fallen) {
			return;
		}
		++fallen->deaths;
		if (auto* round = RoundOf(victim)) {
			++round->deaths;
		}
		if (auto* player = Of(killer); player && player != fallen) {
			++player->kills;
			if (auto* round = RoundOf(killer)) {
				++round->kills;
			}
		}
	}

	void ArenaTally::Earned(uint8_t player, uint32_t dna) {
		if (player < mDNA.size()) {
			mDNA[player] = dna;
		}
	}

	void ArenaTally::KeepHeroes(uint8_t player, const Round& heroes) {
		if (auto* round = RoundOf(player)) {
			round->heroes = heroes.heroes;
			round->health = heroes.health;
			round->power = heroes.power;
		}
	}

	RakNet::ArenaPlayerResult* ArenaTally::Of(uint8_t player) {
		return player < mPlayers.size() ? &mPlayers[player] : nullptr;
	}

	ArenaTally::Round* ArenaTally::RoundOf(uint8_t player) {
		auto* result = Of(player);
		return result && mRound < result->rounds.size() ? &result->rounds[mRound] : nullptr;
	}
}
