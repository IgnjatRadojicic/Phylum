
#ifndef _GAME_LEVELGEOMETRY_HEADER
#define _GAME_LEVELGEOMETRY_HEADER

// Include
#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <istream>
#include <optional>
#include <string>
#include <vector>

// Game
namespace Game {
	// LevelGeometry
	// The walls and the ground of a level, which shots stop at and nobody sees through. The shapes are the
	// game's own (scripts/wall_shapes.py). In a level without them nothing is in the way.
	class LevelGeometry {
		public:
			// One solid body, or a patch of the ground.
			struct Piece {
				bool isClosed = false;  // A body: inside it is as solid as its surface
				std::vector<glm::vec3> corners;
				std::vector<std::array<uint16_t, 3>> triangles;  // Of a body: anticlockwise from outside
			};

			LevelGeometry() = default;
			explicit LevelGeometry(std::vector<Piece> pieces);

			bool Load(const std::string& levelName);
			static std::optional<std::vector<Piece>> Read(std::istream& stream);

			struct Contact {
				float progress = 0;  // From 0 at the start of the line to 1 at its end
				glm::vec3 point {};  // Where the surface is touched
			};

			// Where a ball that moves along a line first touches something solid. One that starts in a
			// body has gone nowhere.
			std::optional<Contact> Sweep(const glm::vec3& from, const glm::vec3& to, float radius) const;
			// Whether nothing is in a ball's way. What touches it at the start already does not count (0x9e4c10).
			bool IsClear(const glm::vec3& from, const glm::vec3& to, float radius) const;

		private:
			struct BoundedPiece {
				Piece piece;
				glm::vec3 minimum {};
				glm::vec3 maximum {};
			};

			std::vector<BoundedPiece> mPieces;
	};
}

#endif
