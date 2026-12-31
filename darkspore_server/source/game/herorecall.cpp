
// Include
#include "herorecall.h"

#include "instance.h"
#include "modifiersystem.h"
#include "object.h"
#include "player.h"

#include "utils/functions.h"

#include <algorithm>

// Game
namespace Game {
	HeroRecall::HeroRecall(Instance& game) : mGame(game) {}

	bool HeroRecall::Start(const std::shared_ptr<Player>& player, uint32_t next) {
		const auto hero = player ? player->GetDeployedCharacterObject() : nullptr;
		if (!hero || hero->IsDead() || hero->IsInSquadReserve()) {
			return false;
		}

		const auto modifier = mGame.GetModifiers().RequestByGuid(utils::hash_id("RecallModifier"), hero->GetId(), {});
		if (modifier == 0) {
			return false;
		}
		mLeaving.push_back({ player, next, modifier });
		return true;
	}

	void HeroRecall::HasLeft(const Player& player) {
		for (auto& leaving : mLeaving) {
			if (leaving.player.lock().get() == &player) {
				leaving.isGone = true;
			}
		}
	}

	void HeroRecall::Update() {
		const auto stays = [&](const Leaving& leaving) {
			return !leaving.isGone && mGame.GetModifiers().GetManager().Get(leaving.modifier) != nullptr;
		};
		const auto firstGone = std::stable_partition(mLeaving.begin(), mLeaving.end(), stays);
		const std::vector<Leaving> gone(firstGone, mLeaving.end());
		mLeaving.erase(firstGone, mLeaving.end());
		for (const auto& leaving : gone) {
			mGame.SwapCharacter(leaving.player.lock(), leaving.next);
		}
	}
}
