
// Include
#include "dropthrower.h"
#include "instance.h"
#include "lobarc.h"
#include "navigation.h"
#include "object.h"

#include "utils/functions.h"

// Game
namespace Game {
	DropThrower::DropThrower(Instance& game, const Object& source) :
		mGame(game),
		mFrom(source.GetPosition()),
		mRing(source.GetPosition(), source.GetFootprintRadius(), [] { return utils::random::get(0.f, 1.f); }) {}

	glm::vec3 DropThrower::Throw(const ObjectPtr& object) {
		constexpr float height = 2.5f;

		const auto to = mRing.Next([this](const glm::vec3& point) { return GroundAt(point); });
		object->SetPosition(mFrom);
		object->SetHasCollision(true);
		if (const auto arc = LobArc::Build(mFrom, to, height, flightMs / 1000.f, 0.f); arc && object->HasLocomotionData()) {
			object->SetMovementType(MovementType::Lobbed);
			object->GetLocomotionData()->StartLob(*arc, mGame.GetTime(), true, false);
		} else {
			object->SetPosition(to);
		}
		mGame.SendObjectCreate(object);
		mGame.SendFlight(object);
		return to;
	}

	std::optional<glm::vec3> DropThrower::GroundAt(const glm::vec3& point) const {
		constexpr float nearEnough = 1.f;
		const auto ground = mGame.GetNavigation().Closest(point);
		return glm::distance(glm::vec2(ground), glm::vec2(point)) < nearEnough ? std::optional(ground) : std::nullopt;
	}
}
