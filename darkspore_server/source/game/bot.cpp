
// Include
#include "bot.h"

#include "castpayment.h"
#include "actionevents.h"
#include "instance.h"
#include "modifiersystem.h"
#include "navigation.h"
#include "objectmanager.h"
#include "player.h"

#include "utils/functions.h"

#include <algorithm>
#include <cmath>
#include <format>

#include <glm/gtc/constants.hpp>

// Game
namespace Game {
	namespace {
		// As far as a person's screen shows. In a match on an arena they know where the others are from the map.
		constexpr float sight = 25.f;
		// The ability bar: a hero's own, and one of each hero in the squad (Player::GetAbilityId).
		constexpr std::array<uint8_t, 6> places { 0, 2, 3, 6, 7, 8 };
		// A goal this near to the last one is the same walk.
		constexpr float sameGoal = 1.f;
		// An attack on a place this near is meant for it.
		constexpr float atItsFeet = 3.f;
		// Further away than this, or on ground it cannot walk to, its leader is lost to it.
		constexpr float lostBeyond = 60.f;
		constexpr float besideLeader = 12.f;
		constexpr uint64_t catchUpAfter = 3000; // ms

		BotBrain::Fighter Describe(const Object& object) {
			const float most = object.GetMaxHealth();
			return { object.GetId(), object.GetPosition(), object.GetFootprintRadius(), most > 0 ? object.GetHealth() / most : 0.f, most };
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
		if (!hero || hero->IsInSquadReserve() || (arena && !arena->IsFighting())) {
			return;
		}
		if (CatchUp(hero, now)) {
			return;
		}
		if (!mBrain.IsLooking(now)) {
			return;
		}
		const auto order = mBrain.Decide(Look(hero, now));
		switch (order.kind) {
			case BotBrain::Order::Kind::Nothing: break;
			case BotBrain::Order::Kind::Walk: Walk(hero, order.place); break;
			case BotBrain::Order::Kind::Press: Press(hero, order.index, order.target, now); break;
			case BotBrain::Order::Kind::Swap: Swap(order.index, now); break;
			case BotBrain::Order::Kind::Overdrive: StartOverdrive(hero, now); break;
		}
	}

	void Bot::Warn(const Object& attacker, const ObjectPtr& target, const glm::vec3& place, uint64_t lands) {
		const auto hero = mPlayer->GetDeployedCharacterObject();
		if (!hero || attacker.GetTeam() == hero->GetTeam()) {
			return;
		}
		if (target == hero || (!target && glm::distance(place, hero->GetPosition()) < atItsFeet)) {
			mThreat = BotBrain::Threat { attacker.GetPosition(), lands };
		}
	}

	ObjectPtr Bot::FindLeader(const ObjectPtr& hero) const {
		ObjectPtr nearest;
		if (mGame.GetArena()) {
			return nearest;
		}
		const auto distance = [&](const Object& object) { return glm::distance(object.GetPosition(), hero->GetPosition()); };
		for (const auto& [_, player] : mGame.GetPlayers()) {
			const auto other = player->IsBot() ? nullptr : player->GetDeployedCharacterObject();
			if (other && other != hero && !other->IsDead() && (!nearest || distance(*other) < distance(*nearest))) {
				nearest = other;
			}
		}
		return nearest;
	}

	bool Bot::CatchUp(const ObjectPtr& hero, uint64_t now) {
		const auto leader = hero->IsDead() ? nullptr : FindLeader(hero);
		if (!leader) {
			mLostSince.reset();
			return false;
		}
		const auto& place = leader->GetPosition();
		const auto& navigation = mGame.GetNavigation();
		const auto distance = glm::distance(place, hero->GetPosition());
		// Beside the leader nobody is lost, even when the leader stands where the map has no ground, such as the edge of a pad.
		if (distance <= besideLeader || (distance <= lostBeyond && navigation.IsReachable({ hero->GetPosition(), hero->GetFootprintRadius() }, place))) {
			mLostSince.reset();
			return false;
		}
		if (now < mLostSince.value_or(now) + catchUpAfter) {
			mLostSince = mLostSince.value_or(now);
			return false;
		}
		mLostSince.reset();
		mGoal.reset();
		// Each on a side of their own
		const auto side = glm::half_pi<float>() * mPlayer->GetId();
		const auto beside = glm::vec3(std::cos(side), std::sin(side), 0) * (hero->GetFootprintRadius() + leader->GetFootprintRadius());
		mGame.TeleportObject(hero, navigation.Closest(place + beside));
		mGame.GetLua().Trace(std::format("BOT catches up object={} with={}", hero->GetId(), leader->GetId()));
		return true;
	}

	BotBrain::View Bot::Look(const ObjectPtr& hero, uint64_t now) const {
		BotBrain::View view;
		view.now = now;
		view.self = Describe(*hero);
		view.canAct = !IsHeld(*hero, now) && mGame.GetModifiers().GetManager().GetController(hero->GetId()) == 0;
		view.canSwap = mPlayer->CanSwap(now);
		view.canOverdrive = mPlayer->GetOverdrive().CanStart();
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
				auto foe = Describe(*object);
				foe.isInSight = mGame.GetObjectManager().IsInLineOfSight(hero, object, object->GetPosition());
				view.foes.push_back(foe);
			}
		}
		if (const auto leader = FindLeader(hero)) {
			view.leader = Describe(*leader);
		}
		view.buttons = GetButtons(hero);
		if (mThreat && mThreat->lands > now) {
			view.threat = mThreat;
		}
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
			const auto cooldown = CastPayment(*hero, *ability, id, rank).GetCost().cooldownMs;
			buttons.push_back({ place, UseOf(*ability), ability->GetReach(rank), mGame.IsCastReady(hero, id, rank), cooldown });
		}
		return buttons;
	}

	void Bot::Walk(const ObjectPtr& hero, const glm::vec3& place) {
		const auto& locomotion = hero->GetLocomotionData();
		// A blow that threw it ends the walk, so then it sets out again.
		const bool isOnItsWay = mGoal && locomotion && locomotion->GetWalkDistanceLeft() > 0;
		if (!locomotion || (isOnItsWay && glm::distance(*mGoal, place) < sameGoal)) {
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

	bool Bot::IsHeld(const Object& hero, uint64_t now) const {
		return now < mFreeAt || (mHeldBy != 0 && mGame.GetLua().HasCastOf(hero.GetId(), mHeldBy));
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
		mGame.UseAbility(hero, cast);
		if (const auto ability = mGame.GetLua().GetAbility(cast.abilityId)) {
			const auto hold = ability->GetHoldTime(hero->GetId(), cast.abilityRank);
			mFreeAt = now + hold.value_or(0);
			mHeldBy = hold ? 0 : cast.abilityId;
		}
	}

	void Bot::StartOverdrive(const ObjectPtr& hero, uint64_t now) {
		constexpr uint64_t release = 400; // Its script's timetorelease
		Stand(hero);
		if (mGame.UseOverdrive(mPlayer)) {
			mFreeAt = now + release;
		}
	}

	void Bot::Swap(uint32_t index, uint64_t now) {
		if (!mPlayer->CanSwap(now) || !mPlayer->CanBringIn(index)) {
			return;
		}
		mGoal.reset();
		mFreeAt = 0;
		mHeldBy = 0;
		mPlayer->StartSwapWait(now);
		mGame.SwapCharacter(mPlayer, index);
	}
}
