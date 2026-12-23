
// Include
#include "overdrive.h"

#include <algorithm>

// Game
namespace Game {
	float Overdrive::GetEnergy() const {
		return mEnergy;
	}

	bool Overdrive::IsActive() const {
		return mActive;
	}

	void Overdrive::Lock() {
		mIsLocked = true;
	}

	void Overdrive::Unlock() {
		mIsLocked = false;
		Fill();
	}

	bool Overdrive::IsLocked() const {
		return mIsLocked;
	}

	bool Overdrive::CanStart() const {
		return !mIsLocked && !mActive && mEnergy >= Capacity;
	}

	bool Overdrive::Start() {
		if (!CanStart()) {
			return false;
		}
		mActive = true;
		return true;
	}

	void Overdrive::AddCharge(float energy, float buildup) {
		const float gained = energy * std::max(0.f, 1.f + buildup);
		mEnergy = std::clamp(mEnergy + gained, 0.f, Capacity);
	}

	void Overdrive::Fill() {
		mEnergy = Capacity;
	}

	bool Overdrive::Drain(float seconds, float durationIncrease) {
		if (!mActive) {
			return false;
		}
		// A hero with 100% would never run out, so some drain always stays.
		constexpr float leastDrain = 0.1f;
		mEnergy -= DrainPerSecond * std::max(leastDrain, 1.f - durationIncrease) * seconds;
		if (mEnergy > 0.f) {
			return false;
		}
		Stop();
		return true;
	}

	void Overdrive::Stop() {
		mActive = false;
		mEnergy = 0.f;
	}
}
