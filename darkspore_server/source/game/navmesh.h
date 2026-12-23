#ifndef _GAME_NAVMESH_HEADER
#define _GAME_NAVMESH_HEADER

// Include
#include "navlayer.h"

#include <filesystem>
#include <optional>
#include <span>
#include <vector>

// Game
namespace Game {
	// NavMesh
	// A level's walking map, made by EA and shipped with the game: one layer for each size of creature.
	// scripts/nav_maps.py takes them out of the game's packages. The format is Darkspin's finding
	// (server/navigation/bfx.go), checked against the markers of 1-1.
	class NavMesh {
		public:
			// Layers go from the narrowest creature to the widest.
			explicit NavMesh(std::vector<NavLayer> layers);

			static std::optional<NavMesh> Load(const std::filesystem::path& path);
			static std::optional<NavMesh> Parse(std::span<const uint8_t> data);

			// The narrowest layer a creature of this radius fits on, or the widest there is.
			const NavLayer& LayerFor(float radius) const;
			// The layer for questions about no creature in particular: the last but one (0x9e8dc0).
			const NavLayer& CommonLayer() const;

			const std::vector<NavLayer>& GetLayers() const;

		private:
			std::vector<NavLayer> mLayers;
	};
}

#endif
