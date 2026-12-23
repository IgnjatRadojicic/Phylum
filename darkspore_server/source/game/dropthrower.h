
#ifndef _GAME_DROPTHROWER_HEADER
#define _GAME_DROPTHROWER_HEADER

// Include
#include "dropring.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <optional>

// Game
namespace Game {
	class Instance;
	class Object;

	// DropThrower
	// Throws what one thing drops into the world, each to a free spot around it.
	class DropThrower {
		public:
			static constexpr uint64_t flightMs = 500;

			DropThrower(Instance& game, const Object& source);

			// Where the source stands.
			const glm::vec3& GetFrom() const { return mFrom; }

			// The object appears for the players. Where it lands.
			glm::vec3 Throw(const std::shared_ptr<Object>& object);

		private:
			std::optional<glm::vec3> GroundAt(const glm::vec3& point) const;

		private:
			Instance& mGame;
			glm::vec3 mFrom {};
			DropRing mRing;
	};
}

#endif
