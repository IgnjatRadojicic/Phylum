
// Include
#include "aiphases.h"

#include <algorithm>
#include <utility>

// Game
namespace Game {
	AIPhases::AIPhases(std::vector<Node> nodes) : mNodes(std::move(nodes)) {
		auto first = std::ranges::find_if(mNodes, [](const Node& node) { return node.isPhase && node.isStart; });
		if (first == mNodes.end()) {
			first = std::ranges::find_if(mNodes, &Node::isPhase);
		}
		if (first != mNodes.end()) {
			mCurrent = static_cast<size_t>(first - mNodes.begin());
		}
	}

	std::optional<size_t> AIPhases::Current() const {
		return mCurrent;
	}

	void AIPhases::Advance(const HoldsFn& holds) {
		if (!mCurrent) {
			return;
		}

		for (const auto index : mNodes[*mCurrent].outputs) {
			const auto* condition = At(index);
			if (!condition || condition->isPhase || mSpent.contains(index)) {
				continue;
			}
			const auto next = PhaseAfter(*condition);
			if (!next || !holds(static_cast<size_t>(index))) {
				continue;
			}
			if (condition->activatesOnce) {
				mSpent.insert(index);
			}
			mCurrent = next;
			return;
		}
	}

	const AIPhases::Node* AIPhases::At(int32_t index) const {
		return index >= 0 && static_cast<size_t>(index) < mNodes.size() ? &mNodes[index] : nullptr;
	}

	std::optional<size_t> AIPhases::PhaseAfter(const Node& condition) const {
		for (const auto index : condition.outputs) {
			if (const auto* node = At(index); node && node->isPhase) {
				return static_cast<size_t>(index);
			}
		}
		return std::nullopt;
	}
}
