// Include
#include "squadsharing.h"

#include <algorithm>
#include <vector>

// Game
namespace Game {
	// SquadSharing
	void SquadSharing::Heal(std::span<Reserve> reserves, float amount) {
		std::vector<Reserve*> open;
		for (auto& reserve : reserves) {
			open.push_back(&reserve);
		}
		// Fullest first, so what it leaves over is known before the others get their part.
		std::ranges::sort(open, {}, [](const Reserve* reserve) { return reserve->maxHealth - reserve->health; });
		for (size_t i = 0; i < open.size(); ++i) {
			const float part = amount / static_cast<float>(open.size() - i);
			const float taken = std::clamp(open[i]->maxHealth - open[i]->health, 0.f, part);
			open[i]->health += taken;
			amount -= taken;
		}
	}

	float SquadSharing::Hurt(std::span<Reserve> reserves, float amount) {
		constexpr float leastHealth = 1.f;
		const float part = amount / static_cast<float>(reserves.size() + 1);
		for (auto& reserve : reserves) {
			const float taken = std::clamp(reserve.health - leastHealth, 0.f, part);
			reserve.health -= taken;
			amount -= taken;
		}
		return amount;
	}
}
