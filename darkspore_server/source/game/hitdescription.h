#ifndef _GAME_HITDESCRIPTION_HEADER
#define _GAME_HITDESCRIPTION_HEADER

// Include
#include "attributes.h"
#include "noun.h"

#include <glm/glm.hpp>

#include <cstdint>

// Game
namespace Game {
	// What scripts can ask about the last hit something took (nHitDescriptors in the game's Lua).
	enum class HitFlag : uint32_t {
		Critical = 1 << 0,
		SourcePhysical = 1 << 1,
		SourceEnergy = 1 << 2,
		TypeTechnology = 1 << 3,
		TypeSpacetime = 1 << 4,
		TypeLife = 1 << 5,
		TypeElements = 1 << 6,
		TypeSupernatural = 1 << 7,
		AoE = 1 << 8,
		DoT = 1 << 9,
		Knockback = 1 << 10
	};

	struct HitDescription {
		uint32_t flags = 0;
		glm::vec3 direction {};
		uint32_t attacker = 0;

		bool Has(HitFlag flag) const;

		// Approximate: nothing sets Knockback, since what did was only on EA's servers.
		static HitDescription Of(bool critical, DamageSource source, DamageType type, Descriptors descriptors, const glm::vec3& direction);
	};

	// The animation of someone this hit killed (Darkspore.exe 0xa018d0).
	CharacterAnimationType DeathAnimationFor(const HitDescription& hit);
}

#endif
