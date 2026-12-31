// Include
#include "levellayout.h"

#include "utils/functions.h"

#include <algorithm>
#include <limits>
#include <map>
#include <numeric>
#include <random>

// Game
namespace Game::LevelLayout {
	namespace {
		constexpr uint32_t ungrouped = utils::hash_id("none");

		// The client's own generator (0xae52a0): a multiplication, read as a signed number and moved
		// into 0..1.
		class ClientRandom {
			public:
				explicit ClientRandom(uint32_t seed) : mState(seed) {}

				double Next() {
					mState *= 0x278DDE6D;
					const double value = static_cast<int32_t>(mState) / 4294967296.0 + 0.5;
					return value >= 1 ? 0 : value;
				}

			private:
				uint32_t mState;
		};
	}

	std::vector<size_t> Select(std::span<const Option> options, uint32_t seed) {
		std::vector<size_t> selected;

		// The client goes through the groups by their hash, each taking the next random number.
		std::map<uint32_t, std::vector<size_t>> groups;
		for (size_t i = 0; i < options.size(); ++i) {
			if (options[i].group == ungrouped) {
				selected.push_back(i);
			} else {
				groups[options[i].group].push_back(i);
			}
		}

		ClientRandom random(seed);
		for (auto& [group, members] : groups) {
			const float total = std::accumulate(members.begin(), members.end(), 0.f,
				[&options](float sum, size_t i) { return sum + options[i].weight; });

			// Lightest first. The client's sort keeps the order of equal weights only up to 28 sets;
			// the game's largest group has far fewer.
			std::ranges::stable_sort(members, {}, [&options](size_t i) { return options[i].weight; });

			const double draw = random.Next();
			float reached = 0;
			for (const size_t i : members) {
				reached += options[i].weight / total;
				if (draw <= reached) {
					selected.push_back(i);
					break;
				}
			}
		}
		return selected;
	}

	bool IsAutomatic(uint32_t seed) {
		return seed == 0 || seed == std::numeric_limits<uint32_t>::max();
	}

	uint32_t RollSeed() {
		std::random_device device;
		uint32_t seed = device();
		while (IsAutomatic(seed)) {
			seed = device();
		}
		return seed;
	}

	uint32_t RollSeed(const std::function<bool(uint32_t seed)>& willDo) {
		constexpr int tries = 100;
		uint32_t seed = RollSeed();
		for (int i = 1; i < tries && !willDo(seed); ++i) {
			seed = RollSeed();
		}
		return seed;
	}
}
