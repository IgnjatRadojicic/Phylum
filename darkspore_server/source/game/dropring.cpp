// Include
#include "dropring.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <utility>

// Game
namespace Game {
	namespace {
		constexpr float spacing = 2.5f;
		constexpr float scatter = spacing * 0.25f;
		constexpr float smallestRadius = 1.f;
		constexpr float fullTurn = 2.f * std::numbers::pi_v<float>;
		constexpr int mostRings = 4;
		constexpr int mostPlaces = 32;
	}

	DropRing::DropRing(const glm::vec3& center, float footprint, Roll roll)
		: mRoll(std::move(roll)), mCenter(center), mRadius(std::max(footprint, smallestRadius)), mTurn(mRoll() * fullTurn) {}

	glm::vec3 DropRing::Next(const GroundAt& groundAt) {
		while (!mPlaces.empty() || WidenRing()) {
			const float angle = mTurn + static_cast<float>(mPlaces.back()) * mStep;
			mPlaces.pop_back();

			const float distance = mRadius + mRoll() * scatter;
			if (const auto ground = groundAt(mCenter + glm::vec3(std::cos(angle), std::sin(angle), 0.f) * distance)) {
				return *ground;
			}
		}
		return mCenter;
	}

	bool DropRing::WidenRing() {
		if (mRings >= mostRings) {
			return false;
		}
		++mRings;
		mRadius += spacing;

		mPlaces.resize(std::min(static_cast<int>(mRadius * fullTurn * 0.5f), mostPlaces));
		mStep = fullTurn / static_cast<float>(mPlaces.size());
		std::iota(mPlaces.begin(), mPlaces.end(), 0);
		for (size_t i = mPlaces.size(); i > 1; --i) {
			std::swap(mPlaces[i - 1], mPlaces[std::min(static_cast<size_t>(mRoll() * static_cast<float>(i)), i - 1)]);
		}
		return true;
	}
}
