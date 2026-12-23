// Include
#include "leveltrigger.h"

// Game
namespace Game {
	LevelTrigger::LevelTrigger(const TriggerVolumeData& data, const glm::vec3& position, float degrees)
		: mArea(data.AreaAt(position, degrees)), mDwell(static_cast<uint64_t>(data.secondsToActivate * 1000.f)),
		mActivation(data.activation), mIsOnceOnly(data.isOnceOnly) {}

	LevelTrigger::Events LevelTrigger::Update(const std::vector<Visitor>& visitors, uint64_t now) {
		Events events;
		if (mIsSpent) {
			return events;
		}

		const auto inside = FindInside(visitors);
		std::erase_if(mStays, [&](const auto& entry) {
			const auto& [key, stay] = entry;
			if (inside.contains(key)) {
				return false;
			}
			if (stay.hasCounted) {
				events.exited.push_back(stay.hero);
			}
			return true;
		});

		for (const auto& [key, hero] : inside) {
			auto& stay = mStays.try_emplace(key, Stay { hero, now }).first->second;
			stay.hero = hero;
			if (!stay.hasCounted && now - stay.since >= mDwell) {
				stay.hasCounted = true;
				events.entered.push_back(hero);
				if (mIsOnceOnly) {
					mIsSpent = true;
					break;
				}
			}
		}
		return events;
	}

	std::map<uint32_t, uint32_t> LevelTrigger::FindInside(const std::vector<Visitor>& visitors) const {
		std::map<uint32_t, uint32_t> inside;
		for (const auto& visitor : visitors) {
			if (mArea.Touches(visitor.position, visitor.radius)) {
				inside.emplace(visitor.player, visitor.hero);
			}
		}

		const bool isTogether = mActivation == TriggerActivation::FirstHero || mActivation == TriggerActivation::AllHeroes;
		if (!isTogether || inside.empty()) {
			return inside;
		}
		if (mActivation == TriggerActivation::AllHeroes && inside.size() < visitors.size()) {
			return {};
		}
		return { { 0, inside.begin()->second } };
	}
}
