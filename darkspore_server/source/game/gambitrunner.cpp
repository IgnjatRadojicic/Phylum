
// Include
#include "gambitrunner.h"

#include "castpayment.h"
#include "conditionregistry.h"
#include "gambitorder.h"
#include "objectmanager.h"

#include "utils/functions.h"

// Game
namespace Game {
	GambitRunner::GambitRunner(Object& object, Lua& lua, BestTargetFn bestTarget) :
		mObject(object), mLua(lua), mBestTarget(std::move(bestTarget)) {}

	std::optional<GambitCast> GambitRunner::Choose(const Phase& phase, uint8_t& cursor) const {
		const auto& gambits = phase.GetGambit();
		if (gambits.empty()) {
			return std::nullopt;
		}

		switch (phase.GetType()) {
			case PhaseType::Sequential: {
				if (cursor >= gambits.size()) {
					cursor = 0;
				}
				auto cast = Try(gambits[cursor]);
				if (cast) {
					cursor = static_cast<uint8_t>((cursor + 1) % gambits.size());
				}
				return cast;
			}

			case PhaseType::Random: {
				const auto index = utils::random::get<uint32_t>(0, static_cast<uint32_t>(gambits.size() - 1));
				return Try(gambits[index]);
			}

			case PhaseType::PrioritizedList:
			default: {
				GambitOrder order;
				std::optional<GambitCast> walk;
				for (const auto& gambit : gambits) {
					auto cast = Try(gambit);
					if (!cast) {
						continue;
					}
					switch (order.Judge(cast->inReach, cast->ability->ShouldPursue())) {
						case GambitOrder::Verdict::Cast: return cast;
						case GambitOrder::Verdict::WalkUp: walk = std::move(cast); break;
						case GambitOrder::Verdict::Skip: break;
					}
				}
				return walk;
			}
		}
	}

	std::optional<GambitCast> GambitRunner::Try(const GambitDefinition& gambit) const {
		// The cheap checks first: conditions and costs run scripts.
		const auto ability = mLua.GetAbility(gambit.GetAbility());
		if (!ability || mObject.HasCooldown(ability->GetId())) {
			return std::nullopt;
		}

		const auto descriptors = utils::enum_wrapper { ability->GetDescriptors() };
		if (!descriptors.test(Descriptors::IsBasic) && mObject.GetAttributeValue(AttributeType::Silence) != 0) {
			return std::nullopt;
		}

		auto& conditions = mLua.GetConditions();
		const auto result = conditions.Evaluate(gambit.GetCondition(), gambit.GetConditionProperties(), mObject.GetId());
		if (!result.passed) {
			return std::nullopt;
		}

		GambitCast cast { ability };
		if (result.targetId != 0) {
			cast.target = mObject.GetObjectManager().Get(result.targetId);
		} else if (!result.position) {
			// The condition named neither someone nor a place (Distance only says yes or no), so the
			// gambit goes at whatever the AI is fighting. The client has no chooser to read this from;
			// nearly every ability behind such a condition is an attack that needs a target.
			cast.target = mBestTarget();
			// Behind a condition it may be for the agent itself (a pet follows its owner).
			if (!cast.target && !conditions.Contains(gambit.GetCondition())) {
				return std::nullopt;
			}
		}

		if (result.position) {
			cast.position = *result.position;
		} else {
			cast.position = cast.target ? cast.target->GetPosition() : mObject.GetPosition();
		}

		if (!CastPayment(mObject, *ability, ability->GetId(), mObject.GetNPCRank()).CanPay()) {
			return std::nullopt;
		}
		// Out of range it still goes if the agent can walk up to the target first (AI::Pursue); a
		// turret cannot.
		cast.inReach = CanReach(*ability, cast.target);
		// Locomotion, not speed: a pet's speed reads 0 here (its MovementSpeedBuff is 0, as Darkspin
		// sends it too) though the client walks it.
		if (!cast.inReach && !mObject.HasLocomotionData()) {
			return std::nullopt;
		}
		return cast;
	}

	float GambitRunner::Range(const GambitCast& cast) const {
		return cast.ability ? cast.ability->GetRange(mObject.GetNPCRank(), mObject.GetId()) : 0.f;
	}

	float GambitRunner::ReachDistance(const GambitCast& cast) const {
		// Centre to centre, inside the range by as much as the client's follow goes (0xfcf3f0).
		constexpr float partOfRange = 0.9f;
		const float range = Range(cast);
		const float radii = mObject.GetFootprintRadius() + (cast.target ? cast.target->GetFootprintRadius() : 0.f);
		return range * partOfRange + radii;
	}

	bool GambitRunner::CanReach(const Ability& ability, const ObjectPtr& target) const {
		if (!target) {
			return true;
		}

		const float range = ability.GetRange(mObject.GetNPCRank(), mObject.GetId());
		if (range <= 0) {
			return range == 0;
		}
		if (target.get() != &mObject && !ability.IsAbleToHit(mObject.shared_from_this(), target, target->GetPosition(), mObject.GetNPCRank())) {
			return false;
		}

		// Edge to edge, as nGameObject.GetObjectDistance measures.
		const float gap = glm::distance(mObject.GetPosition(), target->GetPosition()) - mObject.GetFootprintRadius() - target->GetFootprintRadius();
		return gap <= range;
	}
}
