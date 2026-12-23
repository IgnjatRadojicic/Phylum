// Include
#include "navigation.h"
#include "gamefile.h"

#include <algorithm>
#include <iostream>

// Game
namespace Game {
	Navigation::Navigation(NavMesh mesh) : mMesh(std::move(mesh)) {}

	bool Navigation::Load(const std::string& levelName) {
		mMesh.reset();
		if (const auto path = GameFile::Find("data/serverdata/navigation/" + levelName + ".bfx"); !path.empty()) {
			mMesh = NavMesh::Load(path);
		}
		if (!mMesh) {
			std::cout << "Navigation: no walking map for '" << levelName << "' (scripts/nav_maps.py)." << std::endl;
		}
		return mMesh.has_value();
	}

	glm::vec3 Navigation::Closest(const glm::vec3& point, std::optional<float> radius) const {
		if (!mMesh) {
			return point;
		}
		const auto spot = (radius ? mMesh->LayerFor(*radius) : mMesh->CommonLayer()).Nearest(point);
		return spot ? spot->position : point;
	}

	glm::vec3 Navigation::ClosestReachable(const Walker& walker, const glm::vec3& point) const {
		if (!mMesh) {
			return point;
		}
		const auto& layer = mMesh->LayerFor(walker.radius);
		const auto start = layer.Nearest(walker.position);
		return start ? layer.Nearest(point, NavLayer::anywhere, start->island)->position : walker.position;
	}

	bool Navigation::IsReachable(const Walker& walker, const glm::vec3& point) const {
		return IsReachable(walker, point, 5.f, 5.f);
	}

	bool Navigation::IsReachableExact(const Walker& walker, const glm::vec3& point) const {
		return IsReachable(walker, point, 0.1f, 1.f);
	}

	bool Navigation::IsReachable(const Walker& walker, const glm::vec3& point, float below, float above) const {
		if (!mMesh) {
			return true;
		}
		// The client compares the square of the distance across the ground with 0.01.
		constexpr float reach = 0.1f;

		const auto& layer = mMesh->LayerFor(walker.radius);
		const auto start = layer.Nearest(walker.position);
		const auto spot = layer.Nearest(point);
		if (!start || !spot || start->island != spot->island) {
			return false;
		}
		const auto off = point - spot->position;
		return off.z >= -below && off.z <= above && glm::length(glm::vec2(off)) < reach;
	}

	glm::vec3 Navigation::Slide(const Walker& walker, const glm::vec3& to) const {
		if (!mMesh) {
			return to;
		}
		const auto& layer = mMesh->LayerFor(walker.radius);
		const auto start = layer.Nearest(walker.position);
		return start ? layer.Probe(*start, to) : walker.position;
	}

	glm::vec3 Navigation::Roll(const Walker& walker, const glm::vec3& to) const {
		if (!mMesh) {
			return to;
		}
		constexpr float farthest = 50.f;
		constexpr float step = 1.f;

		const auto& layer = mMesh->LayerFor(walker.radius);
		const auto start = layer.Nearest(walker.position);
		const float whole = glm::distance(walker.position, to);
		if (!start || whole <= step) {
			return start ? layer.Probe(*start, to) : walker.position;
		}
		for (float distance = std::min(whole, farthest); distance > step; distance -= step) {
			const auto point = glm::mix(walker.position, to, distance / whole);
			if (const auto spot = layer.Nearest(point, step, start->island)) {
				return layer.Probe(*spot, to);
			}
		}
		return walker.position;
	}

	std::vector<glm::vec3> Navigation::Route(const Walker& walker, const glm::vec3& to) const {
		if (!mMesh) {
			return { to };
		}
		auto route = mMesh->LayerFor(walker.radius).FindPath(walker.position, to);
		return route.empty() ? std::vector { walker.position } : route;
	}
}
