
// Include
#include "enemydrops.h"
#include "instance.h"
#include "object.h"
#include "objectmanager.h"

#include <utility>

// Game
namespace Game {
	EnemyDrops::EnemyDrops(Instance& game) : mGame(game) {}

	void EnemyDrops::EnemyDied(const Object& enemy) {
		const auto& noun = enemy.GetNoun();
		const auto data = noun ? noun->GetNonPlayerClassData() : nullptr;
		if (!data || !enemy.CanDropLoot() || enemy.GetPlayerIndex() != 0xFF || enemy.GetOwnerObject()) {
			return;
		}

		uint32_t types = 0;
		for (const auto type : { DropType::Orbs, DropType::Catalysts, DropType::Loot, DropType::DNA }) {
			if (data->CanDrop(type)) {
				types |= std::to_underlying(type);
			}
		}
		if (types != 0) {
			const auto at = mGame.GetTime() + static_cast<uint64_t>(data->GetDropDelay() * 1000.f);
			mPending.push_back({ enemy.GetId(), enemy.GetLastHit().attacker, types, at });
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
		const auto& objects = mGame.GetObjectManager();
		for (const auto& drop : due) {
			if (const auto enemy = objects.Get(drop.enemy)) {
				mGame.DropLoot(enemy, objects.Get(drop.killer), drop.types);
			}
		}
	}
}
