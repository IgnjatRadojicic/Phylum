
// Include
#include "missionstats.h"

#include "object.h"

// Game
namespace Game {
	MissionStats::MissionStats() {
		for (uint8_t player = 0; player < mPlayers.size(); ++player) {
			mPlayers[player].playerIndex = player;
		}
	}

	void MissionStats::Damaged(const Object* attacker, const Object& victim, float amount) {
		if (auto* player = Of(attacker); player && attacker->GetTeam() != victim.GetTeam()) {
			player->damageDealt += amount;
		}
		if (victim.IsPlayerControlled()) {
			if (auto* player = Of(&victim)) {
				player->damageTaken += amount;
			}
		}
	}

	void MissionStats::Healed(const Object* healer, const Object& target, float amount) {
		if (auto* player = Of(healer)) {
			player->healingDone += amount;
		}
		if (target.IsPlayerControlled()) {
			if (auto* player = Of(&target)) {
				player->healingReceived += amount;
			}
		}
	}

	void MissionStats::Killed(const Object* killer, const Object& victim) {
		if (auto* player = Of(killer); player && victim.GetNoun() && victim.GetNoun()->IsCreature() && !victim.IsPlayerControlled()) {
			++player->kills;
		}
	}

	void MissionStats::FoundDNA(uint8_t player, uint32_t amount) {
		if (player < mEarnings.size()) {
			mEarnings[player].dna += amount;
		}
	}

	const MissionStats::Players& MissionStats::GetPlayers() const {
		return mPlayers;
	}

	uint8_t MissionStats::PlayerOf(const Object* object) {
		if (!object) {
			return 0xFF;
		}
		const auto owner = object->GetOwnerObject();
		return owner && object->GetPlayerIndex() == 0xFF ? owner->GetPlayerIndex() : object->GetPlayerIndex();
	}

	RakNet::PlanetData* MissionStats::Of(const Object* object) {
		const auto player = PlayerOf(object);
		return player < mPlayers.size() ? &mPlayers[player] : nullptr;
	}
}
