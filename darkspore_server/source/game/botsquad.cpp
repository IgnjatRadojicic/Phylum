
// Include
#include "botsquad.h"
#include "victimdamage.h"

#include <algorithm>
#include <limits>
#include <tuple>

// Game
namespace Game {
	std::vector<size_t> BotSquad::Pick(std::span<const Hero> heroes, std::span<const uint32_t> enemyTypes, size_t count, const Random& random) {
		using Drawbacks = std::tuple<ptrdiff_t, ptrdiff_t, ptrdiff_t>;
		std::vector<size_t> squad;
		const auto drawbacksOf = [&](const Hero& hero) {
			return Drawbacks(
				std::ranges::count_if(enemyTypes, [&](uint32_t type) { return VictimDamage::IsSameType(hero.type, type); }),
				std::ranges::count_if(squad, [&](size_t other) { return heroes[other].role == hero.role; }),
				std::ranges::count_if(squad, [&](size_t other) { return heroes[other].type == hero.type; }));
		};
		while (squad.size() < std::min(count, heroes.size())) {
			constexpr auto most = std::numeric_limits<ptrdiff_t>::max();
			Drawbacks fewest(most, most, most);
			std::vector<size_t> best;
			for (size_t i = 0; i < heroes.size(); ++i) {
				if (std::ranges::contains(squad, i)) {
					continue;
				}
				const auto drawbacks = drawbacksOf(heroes[i]);
				if (drawbacks < fewest) {
					fewest = drawbacks;
					best.clear();
				}
				if (drawbacks == fewest) {
					best.push_back(i);
				}
			}
			squad.push_back(best[random(best.size())]);
		}
		return squad;
	}
}
