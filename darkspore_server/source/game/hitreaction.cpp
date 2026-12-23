// Include
#include "hitreaction.h"
#include "utils/functions.h"

#include <array>
#include <cmath>

// Game
namespace {
	// From EA's tuning file (0x3B01D7F6). The names of the angles are confirmed by their hash. The shares
	// are those the client picks a hero's hit sound by (0x4e2ca0); their names were not recovered.
	constexpr float SideDamageAngle = 45.f;
	constexpr float BehindDamageAngle = 135.f;
	constexpr float MediumHitShare = 0.03f;
	constexpr float HeavyHitShare = 0.06f;
}

namespace Game {
	HitSide SideHit(const glm::vec3& facing, const glm::vec3& direction) {
		const glm::vec2 ahead(facing);
		const glm::vec2 source(-direction);
		if (glm::dot(ahead, ahead) <= 0.f || glm::dot(source, source) <= 0.f) {
			return HitSide::Front;
		}

		const float turn = ahead.x * source.y - ahead.y * source.x; // Above zero is to the left
		const float angle = glm::degrees(std::atan2(std::abs(turn), glm::dot(ahead, source)));
		if (angle < SideDamageAngle) {
			return HitSide::Front;
		}
		if (angle > BehindDamageAngle) {
			return HitSide::Back;
		}
		return turn > 0.f ? HitSide::Left : HitSide::Right;
	}

	uint32_t HitReaction(const glm::vec3& facing, const glm::vec3& direction, float healthShare) {
		using utils::hash_id;
		constexpr std::array<std::array<uint32_t, 3>, 4> states {{
			{ hash_id("hit_front_light"), hash_id("hit_front_med"), hash_id("hit_front_heavy") },
			{ hash_id("hit_back_light"), hash_id("hit_back_med"), hash_id("hit_back_heavy") },
			{ hash_id("hit_left_light"), hash_id("hit_left_med"), hash_id("hit_left_heavy") },
			{ hash_id("hit_right_light"), hash_id("hit_right_med"), hash_id("hit_right_heavy") }
		}};

		const size_t strength = healthShare >= HeavyHitShare ? 2 : healthShare >= MediumHitShare ? 1 : 0;
		return states[static_cast<size_t>(SideHit(facing, direction))][strength];
	}
}
