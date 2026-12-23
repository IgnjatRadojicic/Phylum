
// Include
#include "gravityfields.h"

#include "instance.h"
#include "locomotion.h"
#include "object.h"
#include "objectmanager.h"

// Game
namespace Game {
	namespace {
		// How often the client works it out (0xfd289c).
		constexpr uint64_t updateInterval = 250;
	}

	GravityFields::GravityFields(Instance& game) : mGame(game) {}

	void GravityFields::Set(uint32_t object, const GravityField& field) {
		if (field.IsOn()) {
			mFields.insert_or_assign(object, field);
		} else {
			mFields.erase(object);
		}
		mGame.SendGravityField(object, field);
	}

	void GravityFields::Update() {
		if (mGame.GetTime() < mNextUpdate || (mFields.empty() && !mHasPushed)) {
			return;
		}
		mNextUpdate = mGame.GetTime() + updateInterval;

		std::erase_if(mFields, [this](const auto& entry) { return !mGame.GetObjectManager().Get(entry.first); });
		// Once more after the last field, so that nobody keeps its push.
		mHasPushed = !mFields.empty();

		for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
			if (!object->HasLocomotionData()) {
				continue;
			}
			const auto& locomotion = object->GetLocomotionData();
			if (const auto push = PushOn(*object); locomotion->GetExternalForce() != push) {
				locomotion->SetExternalForce(push);
				// A player's client knows its own hero's.
				if (!object->IsPlayerControlled()) {
					mGame.SendExternalForce(object);
				}
			}
		}
	}

	glm::vec3 GravityFields::PushOn(const Object& object) const {
		glm::vec3 push {};
		for (const auto& [id, field] : mFields) {
			const auto& source = mGame.GetObjectManager().Get(id);
			if (source && source->GetTeam() != object.GetTeam()) {
				push += field.PushOn({ source->GetPosition(), source->GetFootprintRadius() }, { object.GetPosition(), object.GetFootprintRadius() },
					object.GetMovementType() == MovementType::Pathfinding);
			}
		}
		return push;
	}
}
