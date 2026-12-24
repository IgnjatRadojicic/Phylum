
// Include
#include "selfcheck.h"
#include "instance.h"
#include "lua.h"
#include "navigation.h"
#include "object.h"
#include "objectmanager.h"

#include <algorithm>
#include <cmath>
#include <format>

// Game
namespace {
	constexpr uint64_t lookEvery = 1000;

	// A creature in the air, thrown or moving house is out of place for a moment.
	constexpr uint32_t fewLooks = 4;
	// Some enemies mend the fallen, and a corpse takes its time to fade.
	constexpr uint32_t corpseLooks = 45;

	constexpr float furthestAside = 2.f;
	constexpr float furthestUpOrDown = 4.f;
}

namespace Game {
	SelfCheck::SelfCheck(Instance& game) : mGame(game) {}

	void SelfCheck::Update() {
		const auto now = mGame.GetTime();
		if (now < mNextLook) {
			return;
		}
		mNextLook = now + lookEvery;

		std::vector<Suspicion> seen;
		for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
			if (!object->IsMarkedForDeletion() && !object->IsInSquadReserve()) {
				Look(object, seen);
			}
		}
		for (const auto& suspicion : mSuspicions.Confirm(seen)) {
			Tell(suspicion);
		}
	}

	void SelfCheck::Look(const ObjectPtr& object, std::vector<Suspicion>& seen) const {
		if (!IsFound(object)) {
			seen.push_back({ "not-found-by-searches", object->GetId(), fewLooks });
		}
		if (object->IsCreature()) {
			LookAtCreature(object, seen);
		}
	}

	void SelfCheck::LookAtCreature(const ObjectPtr& creature, std::vector<Suspicion>& seen) const {
		const auto health = creature->GetHealth();
		if (!std::isfinite(health) || health > creature->GetMaxHealth() + 1) {
			seen.push_back({ "impossible-health", creature->GetId(), fewLooks });
		}
		if (creature->IsDead()) {
			if (!creature->IsPlayerControlled()) {
				seen.push_back({ "corpse-stays", creature->GetId(), corpseLooks });
			}
		} else if (IsOffTheGround(*creature)) {
			seen.push_back({ "off-the-ground", creature->GetId(), fewLooks });
		}
	}

	bool SelfCheck::IsFound(const ObjectPtr& object) const {
		const auto found = mGame.GetObjectManager().GetObjectsInRadius(BoundingSphere(object->GetPosition(), 1), {});
		return std::ranges::find(found, object) != found.end();
	}

	bool SelfCheck::IsOffTheGround(const Object& creature) const {
		const auto& position = creature.GetPosition();
		const auto offset = mGame.GetNavigation().Closest(position, creature.GetFootprintRadius()) - position;
		return glm::length(glm::vec2(offset)) > furthestAside || std::abs(offset.z) > furthestUpOrDown;
	}

	void SelfCheck::Tell(const Suspicion& suspicion) const {
		const auto object = mGame.GetObjectManager().Get(suspicion.object);
		if (!object) {
			return;
		}
		const auto& at = object->GetPosition();
		mGame.GetLua().Trace(std::format("WRONG {} object={} noun={} at={:.1f},{:.1f},{:.1f} health={:.0f} of={:.0f}", suspicion.rule, object->GetId(),
			object->GetNoun() ? object->GetNoun()->GetName() : "none", at.x, at.y, at.z, object->GetHealth(), object->GetMaxHealth()));
	}
}
