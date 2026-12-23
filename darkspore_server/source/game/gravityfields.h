
#ifndef _GAME_GRAVITYFIELDS_HEADER
#define _GAME_GRAVITYFIELDS_HEADER

// Include
#include "gravityfield.h"

#include <cstdint>
#include <map>

// Game
namespace Game {
	class Instance;
	class Object;

	// GravityFields
	// The pulling objects of a level, and what they do to everyone near them of another team.
	class GravityFields {
		public:
			explicit GravityFields(Instance& game);

			// A field without a radius ends it.
			void Set(uint32_t object, const GravityField& field);
			void Update();

		private:
			glm::vec3 PushOn(const Object& object) const;

		private:
			Instance& mGame;
			std::map<uint32_t, GravityField> mFields;
			uint64_t mNextUpdate = 0;
			bool mHasPushed = false;
	};
}

#endif
