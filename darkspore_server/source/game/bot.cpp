
// Include
#include "bot.h"
#include "actionevents.h"
#include "instance.h"
#include "modifiersystem.h"
#include "objectmanager.h"

#include "utils/functions.h"

#include <algorithm>

// Game
namespace Game {
	namespace {
		// As far as a person's screen shows. In a match on an arena they know where the others are from the map.
		constexpr float sight = 25.f;
		// The ability bar: a hero's own, and one of each hero in the squad (Player::GetAbilityId).
		constexpr std::array<uint8_t, 6> places { 0, 2, 3, 6, 7, 8 };
		// A goal this near to the last one is the same walk.
		constexpr float sameGoal = 1.f;

		BotBrain::Fighter Describe(const Object& object) {
			const float most = object.GetMaxHealth();
			return { object.GetId(), object.GetPosition(), object.GetFootprintRadius(), most > 0 ? object.GetHealth() / most : 0.f };
		}

		bool Has(Descriptors all, Descriptors one) {
			return (static_cast<uint32_t>(all) & static_cast<uint32_t>(one)) != 0;
		}

		BotBrain::Button::Use UseOf(const Ability& ability) {
			using Use = BotBrain::Button::Use;
			const auto descriptors = ability.GetDescriptors();
			if (Has(descriptors, Descriptors::IsHoT)) {
				return Use::Heal;
			}
			return Has(descriptors, Descriptors::IsBuff) ? Use::Boost : Use::Attack;
		}
	}

	Bot::Bot(Instance& game, PlayerPtr player, BotBrain::Skill skill) : mGame(game), mPlayer(std::move(player)), mBrain(skill) {}

	void Bot::Update(uint64_t now) {
		const auto hero = mPlayer->GetDeployedCharacterObject();
		const auto* arena = mGame.GetArena();
		if (!hero || (arena && !arena->IsFighting())) {
			return;
		}
		const auto order = mBrain.Decide(Look(hero, now));
		switch (order.kind) {
			case BotBrain::Order::Kind::Nothing: break;
			case BotBrain::Order::Kind::Walk: Walk(hero, order.place); break;
			case BotBrain::Order::Kind::Press: Press(hero, order.index, order.target, now); break;
			case BotBrain::Order::Kind::Swap: Swap(order.index, now); break;
		}
	}

	BotBrain::View Bot::Look(const ObjectPtr& hero, uint64_t now) const {
		BotBrain::View view;
		view.now = now;
		view.self = Describe(*hero);
		view.canAct = now >= mFreeAt && mGame.GetModifiers().GetManager().GetController(hero->GetId()) == 0;
		view.canSwap = mPlayer->CanSwap(now);
		view.onField = mPlayer->GetCurrentDeckIndex();
		for (uint32_t i = 0; i < view.squad.size(); ++i) {
			if (mPlayer->CanBringIn(i)) {
				view.squad[i] = { true, Describe(*mPlayer->GetCharacterObject(i)).health };
			}
		}
		for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
			if (object == hero || !object->IsCreature() || object->IsDead() || object->IsMarkedForDeletion() || object->IsInSquadReserve()) {
				continue;
			}
			if (object->GetTeam() == hero->GetTeam()) {
				if (object->IsPlayerControlled()) {
					view.friends.push_back(Describe(*object));
				}
				continue;
			}
			const bool isKnown = mGame.GetArena() || glm::distance(object->GetPosition(), hero->GetPosition()) <= sight;
			if (isKnown && object->IsTargetable() && object->GetAttributeValue(AttributeType::Intangible) <= 0) {
				view.foes.push_back(Describe(*object));
			}
		}
		view.buttons = GetButtons(hero);
		return view;
	}

	std::vector<BotBrain::Button> Bot::GetButtons(const ObjectPtr& hero) const {
		std::vector<BotBrain::Button> buttons;
		const auto deployed = static_cast<uint8_t>(mPlayer->GetCurrentDeckIndex());
		for (const auto place : places) {
			const auto id = mPlayer->GetAbilityId(deployed, place);
			const auto ability = mGame.GetLua().GetAbility(id);
			if (id == 0 || !ability || mPlayer->IsAbilityLocked(place) || mPlayer->IsSquadAbilityGone(place)) {
				continue;
			}
			const auto rank = static_cast<int32_t>(mPlayer->GetAbilityRank(deployed, place));
			buttons.push_back({ place, UseOf(*ability), ability->GetRange(rank), mGame.IsCastReady(hero, id, rank) });
		}
		return buttons;
	}

	void Bot::Walk(const ObjectPtr& hero, const glm::vec3& place) {
		const auto& locomotion = hero->GetLocomotionData();
		if (!locomotion || (mGoal && glm::distance(*mGoal, place) < sameGoal)) {
			return;
		}
		mGoal = place;
		locomotion->SetGoalPosition(place);
		locomotion->SetPartialGoalPosition(hero->GetPosition());
		mGame.MoveObject(hero, *locomotion, Instance::MoveOrigin::Player);
		if (auto events = mGame.GetActionEvents()) {
			events->StartedNewAction(hero->GetId());
		}
	}

	void Bot::Stand(const ObjectPtr& hero) {
		mGoal.reset();
		if (const auto& locomotion = hero->GetLocomotionData(); locomotion && locomotion->EndPlayerWalk()) {
			mGame.SendHeroPlace(hero);
		}
	}

	void Bot::Press(const ObjectPtr& hero, uint8_t index, uint32_t targetId, uint64_t now) {
		const auto deployed = static_cast<uint8_t>(mPlayer->GetCurrentDeckIndex());
		const auto target = mGame.GetObjectManager().Get(targetId);
		if (!target || mPlayer->IsAbilityLocked(index) || mPlayer->IsSquadAbilityGone(index)) {
			return;
		}

		RakNet::CombatData cast {};
		cast.targetId = targetId;
		cast.cursorPosition = target->GetPosition();
		cast.targetPosition = target->GetPosition();
		cast.abilityId = mPlayer->GetAbilityId(deployed, index);
		cast.abilityRank = mPlayer->GetAbilityRank(deployed, index);

		constexpr uint32_t unscripted = 500; // As for a person (Server::UseCharacterAbility)
		if (cast.abilityId == 0 || !mGame.PayForCast(hero, cast.abilityId, cast.abilityRank, unscripted).allowed) {
			return;
		}
		Stand(hero);
		if (const auto ability = mGame.GetLua().GetAbility(cast.abilityId)) {
			mFreeAt = now + ability->GetReleaseTime(cast.abilityRank);
		}
		mGame.UseAbility(hero, cast);
	}

	void Bot::Swap(uint32_t index, uint64_t now) {
		if (!mPlayer->CanSwap(now) || !mPlayer->CanBringIn(index)) {
			return;
		}
		mGoal.reset();
		mFreeAt = 0;
		mPlayer->StartSwapWait(now);
		mGame.SwapCharacter(mPlayer, index);
	}
}
