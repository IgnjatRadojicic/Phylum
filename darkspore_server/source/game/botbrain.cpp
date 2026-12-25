
// Include
#include "botbrain.h"

#include <algorithm>
#include <ranges>

// Game
namespace Game {
	// What sets one skill apart from another. Darkspin's bots look every 250 ms, use an ability every 4 s, swap below 25 % and
	// flee below 15 % (NOTE-BOTS.md): between Normal and Hard here.
	struct BotBrain::Habits {
		uint64_t lookEvery;    // ms
		uint64_t abilityEvery; // ms
		float healBelow;       // Share of health
		float swapBelow;       // 0 for never
		float fleeBelow;
		bool finishesWeak;     // Prefers a foe who is nearly down
		bool keepsDistance;    // Steps back from a foe who is too close for a ranged hero
		bool overdrives;
		bool stepsAside;       // Out of a blow that takes long to land
		bool savesBig;         // Keeps abilities with a long wait for a crowd or a strong foe
	};

	namespace {
		constexpr uint64_t retreatEvery = 4000; // ms
		constexpr uint64_t retreatFor = 1000;   // ms
		constexpr uint64_t stepAsideEvery = 2500; // ms
		constexpr uint64_t stepAsideTakes = 700;  // ms
		constexpr float stepAsideBy = 5.f;
		constexpr float gotNowhere = 0.3f;   // Less than this between two looks: there is a wall behind it
		constexpr float fleeDistance = 7.f;
		constexpr float betterBy = 0.2f;     // How much healthier another hero has to be to be worth a swap
		constexpr float nearlyDown = 0.2f;
		constexpr float finishWithin = 10.f;
		constexpr float meleeRange = 5.f;    // Heroes who reach further keep away from their foe
		constexpr float comfortable = 0.7f;  // Of the range
		constexpr float tooClose = 0.4f;
		constexpr float inTheFight = 12.f;   // No Overdrive for a foe further off
		constexpr float together = 8.f;      // Foes this near to each other make a crowd
		constexpr int crowd = 3;
		constexpr uint32_t longWait = 15000; // ms
		constexpr float leaderWithin = 6.f;
		constexpr float leash = 20.f;        // From the leader: foes further off are left alone

		using Fighter = BotBrain::Fighter;
		using Order = BotBrain::Order;

		float Gap(const Fighter& a, const Fighter& b) {
			return std::max(0.f, glm::distance(a.position, b.position) - a.radius - b.radius);
		}

		// Straight away from the other, or anywhere when they stand on the same spot.
		glm::vec3 Away(const Fighter& self, const Fighter& other) {
			auto offset = self.position - other.position;
			offset.z = 0;
			return glm::length(offset) > 0.01f ? glm::normalize(offset) : glm::vec3(1, 0, 0);
		}

		const Fighter* Nearest(const Fighter& self, const std::vector<Fighter>& others) {
			const auto nearest = std::ranges::min_element(others, {}, [&](const auto& other) { return Gap(self, other); });
			return nearest != others.end() ? &*nearest : nullptr;
		}

		Order Walk(const glm::vec3& place) { return { .kind = Order::Kind::Walk, .place = place }; }
		Order Press(uint8_t button, uint32_t target) { return { .kind = Order::Kind::Press, .target = target, .index = button }; }
	}

	const BotBrain::Habits& BotBrain::Of(Skill skill) {
		static constexpr Habits easy { 900, 8000, 0.3f, 0.f, 0.f, false, false, false, false, false };
		static constexpr Habits normal { 450, 4500, 0.5f, 0.2f, 0.1f, true, false, true, false, false };
		static constexpr Habits hard { 200, 2500, 0.65f, 0.3f, 0.15f, true, true, true, true, true };
		switch (skill) {
			case Skill::Easy: return easy;
			case Skill::Hard: return hard;
			default: return normal;
		}
	}

	BotBrain::BotBrain(Skill skill) : mHabits(Of(skill)) {}

	bool BotBrain::IsLooking(uint64_t now) const {
		return now >= mNextLook;
	}

	BotBrain::Order BotBrain::Decide(const View& view) {
		if (!IsLooking(view.now)) {
			return {};
		}
		mNextLook = view.now + mHabits.lookEvery;

		if (view.self.health <= 0) {
			return BringInNext(view).value_or(Order {});
		}
		if (!view.canAct) {
			return {};
		}
		if (const auto order = StepAside(view)) {
			return *order;
		}
		if (const auto order = Heal(view)) {
			return *order;
		}
		if (IsRetreating(view)) {
			return {};
		}
		if (const auto* foe = ChooseFoe(view)) {
			if (const auto order = SwapHurt(view)) {
				return *order;
			}
			if (const auto order = Flee(view)) {
				return *order;
			}
			if (mHabits.overdrives && view.canOverdrive && Gap(view.self, *foe) <= inTheFight && IsWorthMuch(view, *foe)) {
				return { .kind = Order::Kind::Overdrive };
			}
			if (const auto order = UseAbility(view, *foe)) {
				return *order;
			}
			return Attack(view, *foe);
		}
		return Follow(view).value_or(Order {});
	}

	std::optional<BotBrain::Order> BotBrain::BringInNext(const View& view) const {
		std::optional<Order> best;
		float health = 0;
		for (uint8_t i = 0; i < view.squad.size(); ++i) {
			if (i != view.onField && view.squad[i].canCome && view.squad[i].health > health) {
				health = view.squad[i].health;
				best = Order { .kind = Order::Kind::Swap, .index = i };
			}
		}
		return best;
	}

	std::optional<BotBrain::Order> BotBrain::SwapHurt(const View& view) const {
		if (!view.canSwap || view.self.health >= mHabits.swapBelow) {
			return std::nullopt;
		}
		const auto next = BringInNext(view);
		return next && view.squad[next->index].health >= view.self.health + betterBy ? next : std::nullopt;
	}

	std::optional<BotBrain::Order> BotBrain::Heal(const View& view) const {
		for (const auto& button : view.buttons) {
			if (button.use != Button::Use::Heal || !button.isReady) {
				continue;
			}
			const auto needsIt = [&](const Fighter& one) { return one.health > 0 && one.health < mHabits.healBelow; };
			if (needsIt(view.self)) {
				return Press(button.index, view.self.id);
			}
			for (const auto& one : view.friends) {
				if (needsIt(one) && Gap(view.self, one) <= button.range) {
					return Press(button.index, one.id);
				}
			}
		}
		return std::nullopt;
	}

	std::optional<BotBrain::Order> BotBrain::StepAside(const View& view) {
		if (!mHabits.stepsAside || !view.threat || view.now < mNextStepAside || view.threat->lands < view.now + stepAsideTakes) {
			return std::nullopt;
		}
		mNextStepAside = view.now + stepAsideEvery;
		mRetreatEnd = std::min(view.threat->lands, view.now + retreatFor);
		mLastPlace = view.self.position;
		mStepsLeft = !mStepsLeft; // The other side the next time, should this one have been a wall
		const auto away = Away(view.self, { .position = view.threat->from });
		return Walk(view.self.position + glm::vec3(-away.y, away.x, 0) * (mStepsLeft ? stepAsideBy : -stepAsideBy));
	}

	std::optional<BotBrain::Order> BotBrain::Flee(const View& view) {
		if (view.self.health >= mHabits.fleeBelow) {
			return std::nullopt;
		}
		return Retreat(view, *Nearest(view.self, view.foes), fleeDistance);
	}

	std::optional<BotBrain::Order> BotBrain::Retreat(const View& view, const Fighter& foe, float distance) {
		if (view.now < mNextRetreat) {
			return std::nullopt;
		}
		mNextRetreat = view.now + retreatEvery;
		mRetreatEnd = view.now + retreatFor;
		mLastPlace = view.self.position;
		return Walk(view.self.position + Away(view.self, foe) * distance);
	}

	bool BotBrain::IsRetreating(const View& view) {
		if (view.now >= mRetreatEnd) {
			return false;
		}
		if (glm::distance(view.self.position, mLastPlace) < gotNowhere) {
			mRetreatEnd = 0;
			return false;
		}
		mLastPlace = view.self.position;
		return true;
	}

	const BotBrain::Fighter* BotBrain::ChooseFoe(const View& view) const {
		const Fighter* nearest = nullptr;
		const Fighter* weakest = nullptr;
		for (const auto& foe : view.foes) {
			if (view.leader && Gap(*view.leader, foe) > leash) {
				continue;
			}
			if (!nearest || Gap(view.self, foe) < Gap(view.self, *nearest)) {
				nearest = &foe;
			}
			if (mHabits.finishesWeak && foe.health < nearlyDown && Gap(view.self, foe) <= finishWithin && (!weakest || foe.health < weakest->health)) {
				weakest = &foe;
			}
		}
		return weakest ? weakest : nearest;
	}

	bool BotBrain::IsWorthMuch(const View& view, const Fighter& foe) {
		const auto isWithIt = [&](const Fighter& one) { return Gap(foe, one) <= together; };
		return foe.mostHealth >= view.self.mostHealth || std::ranges::count_if(view.foes, isWithIt) >= crowd;
	}

	std::optional<BotBrain::Order> BotBrain::UseAbility(const View& view, const Fighter& foe) {
		if (view.now < mNextAbility) {
			return std::nullopt;
		}
		const float gap = Gap(view.self, foe);
		const bool isWorthMuch = IsWorthMuch(view, foe);
		const auto isUseful = [&](const Button& button) {
			if (button.index == 0 || !button.isReady || button.use == Button::Use::Heal) {
				return false;
			}
			if (!foe.isInSight && button.use == Button::Use::Attack && button.range > 0) {
				return false;
			}
			if (mHabits.savesBig && button.cooldown >= longWait && !isWorthMuch) {
				return false;
			}
			return gap <= (button.range > 0 ? button.range : meleeRange);
		};
		// In turn, so that it does not press the same one over and over.
		const Button* next = nullptr;
		const auto turn = [&](const Button& button) { return static_cast<uint8_t>(button.index - mLastAbility - 1); };
		for (const auto& button : view.buttons) {
			if (isUseful(button) && (!next || turn(button) < turn(*next))) {
				next = &button;
			}
		}
		if (!next) {
			return std::nullopt;
		}
		mLastAbility = next->index;
		mNextAbility = view.now + mHabits.abilityEvery;
		return Press(next->index, next->use == Button::Use::Boost ? view.self.id : foe.id);
	}

	BotBrain::Order BotBrain::Attack(const View& view, const Fighter& foe) {
		const auto basic = std::ranges::find(view.buttons, 0, &Button::index);
		const float range = basic != view.buttons.end() && basic->range > 0 ? basic->range : meleeRange;
		const float gap = Gap(view.self, foe);
		const bool isRanged = range > meleeRange;
		if (!foe.isInSight) {
			return Walk(foe.position + Away(view.self, foe) * (view.self.radius + foe.radius));
		}
		if (isRanged && mHabits.keepsDistance && gap < range * tooClose) {
			if (const auto order = Retreat(view, foe, range * comfortable - gap)) {
				return *order;
			}
		}
		if (gap <= range) {
			return basic != view.buttons.end() && basic->isReady ? Press(0, foe.id) : Order {};
		}
		return Walk(foe.position + Away(view.self, foe) * (range * comfortable + view.self.radius + foe.radius));
	}

	std::optional<BotBrain::Order> BotBrain::Follow(const View& view) const {
		const auto& leader = view.leader;
		if (!leader || Gap(view.self, *leader) <= leaderWithin) {
			return std::nullopt;
		}
		return Walk(leader->position + Away(view.self, *leader) * (leaderWithin / 2 + view.self.radius + leader->radius));
	}
}
