
// Include
#include "enemydrops.h"
#include "aicontrol.h"
#include "bossmask.h"
#include "instance.h"
#include "object.h"
#include "objectmanager.h"

#include <utility>

// Game
namespace Game {
	EnemyDrops::EnemyDrops(Instance& game) : mGame(game) {}

	uint32_t EnemyDrops::TypesFrom(const Object& enemy) {
		const auto& noun = enemy.GetNoun();
		const auto data = noun ? noun->GetNonPlayerClassData() : nullptr;
		// What a boss summons drops as well: its data says orbs, which carry the heroes through that fight.
		if (!data || !enemy.CanDropLoot() || enemy.GetPlayerIndex() != 0xFF || IsHeroSummon(enemy)) {
			return 0;
		}

		uint32_t types = 0;
		for (const auto type : { DropType::Orbs, DropType::Catalysts, DropType::Loot, DropType::DNA }) {
			if (data->CanDrop(type)) {
				types |= std::to_underlying(type);
			}
		}
		return types;
	}

	void EnemyDrops::EnemyDied(const ObjectPtr& enemy) {
		if (const auto types = TypesFrom(*enemy)) {
			const auto delayMs = enemy->GetNoun()->GetNonPlayerClassData()->GetDropDelay() * 1000.f;
			mPending.push_back({ enemy, enemy->GetLastHit().attacker, types, mGame.GetTime() + static_cast<uint64_t>(delayMs) });
		}
	}

	void EnemyDrops::Update() {
		// Taken out first: a drop may end in another death.
		std::vector<Pending> due;
		std::erase_if(mPending, [&](const Pending& drop) {
			if (mGame.GetTime() < drop.at) {
				return false;
			}
			due.push_back(drop);
			return true;
		});
		for (const auto& drop : due) {
			mGame.DropLoot(drop.enemy, mGame.GetObjectManager().Get(drop.killer), drop.types);
			if (const auto mask = BossMask::EffectOf(drop.enemy->GetNounId())) {
				ServerEvent event;
				event.mSimpleSwarmEffectId = mask;
				event.mPosition = drop.enemy->GetPosition();
				mGame.SendServerEvent(event);
			}
		}
	}
}
