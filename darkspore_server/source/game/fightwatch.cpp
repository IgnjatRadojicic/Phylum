
// Include
#include "fightwatch.h"

#include "instance.h"
#include "object.h"
#include "objectmanager.h"

// Game
namespace Game {
	// FightWatch
	FightWatch::FightWatch(Instance& game) : mGame(game) {}

	void FightWatch::Update(const std::map<int64_t, PlayerPtr>& players) {
		constexpr uint64_t intervalMs = 250; // As often as enemies think
		if (mGame.GetTime() < mNextUpdate) {
			return;
		}
		mNextUpdate = mGame.GetTime() + intervalMs;

		std::map<uint32_t, uint32_t> attackers;
		for (const auto& creature : mGame.GetObjectManager().GetObjectsOfType({ NounType::Creature })) {
			if (!creature->IsInCombat() || creature->IsDead() || !creature->GetAI()) {
				continue;
			}
			if (const auto target = creature->GetAI()->GetBestTarget()) {
				++attackers[target->GetId()];
			}
		}

		for (const auto& [_, player] : players) {
			for (uint32_t i = 0; i < 3; ++i) {
				if (const auto hero = player->GetCharacterObject(i)) {
					const auto it = attackers.find(hero->GetId());
					hero->SetAttackers(it != attackers.end() && !hero->IsDead() ? it->second : 0);
				}
			}
		}
	}
}
