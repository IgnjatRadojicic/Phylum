
#ifndef _GAME_AIPHASES_HEADER
#define _GAME_AIPHASES_HEADER

// Include
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <unordered_set>
#include <vector>

// Game
namespace Game {
	// AIPhases
	// Where an agent stands in the graph of its AI definition. A phase leads to conditions, and a condition to
	// the phase that follows once it holds: the Verdanth boss devours his spawns at 75, 50 and 25 percent of his
	// health, then always goes back to fighting. Every other enemy has a single phase.
	// The game's files hold the graph; EA's server ran it, so when it looked is read from the data's names here:
	// before each choice of an ability, the outputs in their order.
	class AIPhases {
		public:
			struct Node {
				// The nodes it leads to; below 0 is none.
				std::vector<int32_t> outputs;
				bool isPhase = false;
				bool isStart = false;
				// A condition that lets an agent through a single time.
				bool activatesOnce = false;
			};

			using HoldsFn = std::function<bool(size_t condition)>;

			explicit AIPhases(std::vector<Node> nodes);

			// The node of the phase it is in; none when the definition has no phase.
			std::optional<size_t> Current() const;

			// Goes on to the next phase if a condition for that holds. One step at most.
			void Advance(const HoldsFn& holds);

		private:
			const Node* At(int32_t index) const;
			std::optional<size_t> PhaseAfter(const Node& condition) const;

		private:
			std::vector<Node> mNodes;
			std::optional<size_t> mCurrent;
			std::unordered_set<int32_t> mSpent;
	};
}

#endif
