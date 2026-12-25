
// Include
#include "missionstats.h"

#include "object.h"

#include <utility>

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
			mDeeds[player->playerIndex].pve.Hit(amount);
		}
		if (victim.IsPlayerControlled()) {
			if (auto* player = Of(&victim)) {
				player->damageTaken += amount;
				mDeeds[player->playerIndex].pve.damageTaken += amount;
			}
		}
	}

	void MissionStats::Healed(const Object* healer, const Object& target, float amount) {
		if (auto* player = Of(healer)) {
			player->healingDone += amount;
			mDeeds[player->playerIndex].pve.Heal(amount);
		}
		if (target.IsPlayerControlled()) {
			if (auto* player = Of(&target)) {
				player->healingReceived += amount;
				mDeeds[player->playerIndex].pve.healingReceived += amount;
			}
		}
	}

	void MissionStats::Killed(const Object* killer, const Object& victim) {
		if (victim.IsPlayerControlled()) {
			if (const auto* player = Of(&victim)) {
				++mDeeds[player->playerIndex].pve.deaths;
			}
			return;
		}
		if (auto* player = Of(killer); player && victim.GetNoun() && victim.GetNoun()->IsCreature()) {
			++player->kills;
			CountKill(mDeeds[player->playerIndex], victim.GetNpcType());
		}
	}

	void MissionStats::CountKill(SporeNet::PlayerStats& deeds, NpcType type) {
		switch (type) {
			case NpcType::Boss:
			case NpcType::Captain: ++deeds.bossKills; break;
			case NpcType::Special: ++deeds.specialKills; break;
			default: ++deeds.minionKills; break;
		}
	}

	SporeNet::PlayerStats MissionStats::Take(uint8_t player, uint32_t levelSeconds) {
		if (player >= mDeeds.size()) {
			return {};
		}
		auto deeds = std::exchange(mDeeds[player], {});
		const auto before = std::exchange(mTakenAt[player], levelSeconds);
		deeds.pve.seconds = levelSeconds > before ? levelSeconds - before : 0;
		return deeds;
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
