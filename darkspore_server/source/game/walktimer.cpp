// Include
#include "walktimer.h"

#include <algorithm>

// Game
namespace Game {
	void WalkTimer::Start(const glm::vec3& from, const std::vector<glm::vec3>& corners, float speed) {
		mCorners.assign(1, from);
		mCorners.insert(mCorners.end(), corners.begin(), corners.end());
		mDistances.assign(1, 0.f);
		for (size_t i = 1; i < mCorners.size(); ++i) {
			mDistances.push_back(mDistances.back() + glm::distance(glm::vec2(mCorners[i - 1]), glm::vec2(mCorners[i])));
		}
		// A slow below -100% gives a negative speed, which would walk the timer backwards.
		mSpeed = std::max(speed, 0.f);
		mWalked = mSpeed > 0 ? 0.f : mDistances.back();
		mTaken = 0;
	}

	void WalkTimer::SetSpeed(float speed) {
		mSpeed = std::max(speed, 0.f);
	}

	void WalkTimer::Advance(float seconds) {
		if (IsWalking()) {
			mWalked = std::min(mWalked + mSpeed * seconds, mDistances.back());
		}
	}

	void WalkTimer::Clear() {
		mWalked = mDistances.empty() ? 0.f : mDistances.back();
	}

	void WalkTimer::SetAside(const glm::vec3& place) {
		if (!IsWalking()) {
			return;
		}
		const size_t next = GetNextCorner();
		const size_t taken = mTaken;
		const std::vector<glm::vec3> ahead(mCorners.begin() + next, mCorners.end());
		Start(place, ahead, mSpeed);
		mTaken = taken >= next ? taken - next + 1 : 0;
	}

	void WalkTimer::EndAt(const glm::vec3& place) {
		Start(place, {}, mSpeed);
	}

	float WalkTimer::GetDistanceLeft() const {
		return mDistances.empty() ? 0.f : mDistances.back() - mWalked;
	}

	bool WalkTimer::IsWalking() const {
		return GetDistanceLeft() > 0;
	}

	glm::vec3 WalkTimer::GetPosition() const {
		if (!IsWalking()) {
			return mCorners.empty() ? glm::vec3(0) : mCorners.back();
		}
		const size_t next = GetNextCorner();
		const float leg = mDistances[next] - mDistances[next - 1];
		return glm::mix(mCorners[next - 1], mCorners[next], (mWalked - mDistances[next - 1]) / leg);
	}

	glm::vec3 WalkTimer::GetGoal() const {
		return mCorners.empty() ? glm::vec3(0) : mCorners.back();
	}

	glm::vec3 WalkTimer::GetDirection() const {
		if (!IsWalking()) {
			return glm::vec3(0);
		}
		const size_t next = GetNextCorner();
		return glm::vec3(glm::normalize(glm::vec2(mCorners[next]) - glm::vec2(mCorners[next - 1])), 0.f);
	}

	size_t WalkTimer::GetNextCorner() const {
		return std::ranges::upper_bound(mDistances, mWalked) - mDistances.begin();
	}

	std::optional<glm::vec3> WalkTimer::TakeNextCorner() {
		// Two server updates.
		constexpr float ahead = 0.1f;

		if (!IsWalking()) {
			return std::nullopt;
		}
		const size_t after = std::ranges::upper_bound(mDistances, mWalked + mSpeed * ahead) - mDistances.begin();
		const size_t next = std::min(after, mCorners.size() - 1);
		if (next <= mTaken) {
			return std::nullopt;
		}
		mTaken = next;
		return mCorners[next];
	}

	std::vector<glm::vec3> StopShort(const glm::vec3& from, std::vector<glm::vec3> corners, const glm::vec3& goal, float stop) {
		if (!corners.empty()) {
			stop -= glm::distance(corners.back(), goal);
		}
		while (stop > 0 && !corners.empty()) {
			const auto before = corners.size() > 1 ? corners[corners.size() - 2] : from;
			const auto leg = corners.back() - before;
			const float length = glm::length(leg);
			if (length > stop) {
				corners.back() -= leg * (stop / length);
				break;
			}
			corners.pop_back();
			stop -= length;
		}
		return corners;
	}
}
