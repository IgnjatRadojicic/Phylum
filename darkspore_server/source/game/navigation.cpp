// Include
#include "navigation.h"

#include "detour.h"
#include "gamefile.h"

#include <algorithm>
#include <iostream>

// Game
namespace Game {
	Navigation::Navigation(NavMesh mesh) : mMesh(std::move(mesh)) {}

	bool Navigation::Load(const std::string& levelName) {
		mMesh.reset();
		mObstacles = {};
		if (const auto path = GameFile::Find("data/serverdata/navigation/" + levelName + ".bfx"); !path.empty()) {
			mMesh = NavMesh::Load(path);
		}
		if (!mMesh) {
			std::cout << "Navigation: no walking map for '" << levelName << "' (scripts/nav_maps.py)." << std::endl;
		}
		return mMesh.has_value();
	}

	void Navigation::SetObstacle(uint32_t id, const Obstacles::Box& box) {
		mObstacles.Set(id, box);
	}

	void Navigation::RemoveObstacle(uint32_t id) {
		mObstacles.Remove(id);
	}

	glm::vec3 Navigation::Closest(const glm::vec3& point, std::optional<float> radius) const {
		if (!mMesh) {
			return point;
		}
		const auto& layer = radius ? mMesh->LayerFor(*radius) : mMesh->CommonLayer();
		const auto spot = FreeGround(layer, point, layer.GetRadius());
		return spot ? spot->position : point;
	}

	glm::vec3 Navigation::ClosestReachable(const Walker& walker, const glm::vec3& point) const {
		if (!mMesh) {
			return point;
		}
		const auto& layer = mMesh->LayerFor(walker.radius);
		const auto start = layer.Nearest(walker.position);
		return start ? FreeGround(layer, point, walker.radius, start->island)->position : walker.position;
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
		if (off.z < -below || off.z > above || glm::length(glm::vec2(off)) >= reach) {
			return false;
		}
		// An obstacle on the spot or a closed door on the way there.
		return mObstacles.IsEmpty() || glm::distance(glm::vec2(Route(walker, spot->position).back()), glm::vec2(spot->position)) < reach;
	}

	glm::vec3 Navigation::Slide(const Walker& walker, const glm::vec3& to) const {
		if (!mMesh) {
			return to;
		}
		const auto& layer = mMesh->LayerFor(walker.radius);
		const auto start = layer.Nearest(walker.position);
		if (!start) {
			return walker.position;
		}
		const auto end = layer.Probe(*start, to);
		const auto contact = mObstacles.FirstContact(start->position, end, walker.radius);
		return contact ? layer.Probe(*start, glm::mix(start->position, end, contact->fraction)) : end;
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
		const auto& layer = mMesh->LayerFor(walker.radius);
		const auto start = layer.Nearest(walker.position);
		if (!start) {
			return { walker.position };
		}
		const auto goal = FreeGround(layer, to, walker.radius, start->island)->position;
		const auto route = layer.FindPath(start->position, goal);
		if (mObstacles.IsEmpty()) {
			return route;
		}
		if (const auto around = Around(layer, walker, route)) {
			return *around;
		}
		const auto held = UpToObstacle(walker, route);
		return LongWay(layer, walker, goal, held.back()).value_or(held);
	}

	std::optional<std::vector<glm::vec3>> Navigation::LongWay(const NavLayer& layer, const Walker& walker, const glm::vec3& goal, glm::vec3 heldAt) const {
		// The client cuts the obstacles out of its map, so there the sealed way is simply gone. Here the
		// passage it is held up at is shut, one after the other, until a way is open or none is left.
		constexpr size_t mostPassages = 8;

		std::vector<NavLayer::Passage> shut;
		while (shut.size() < mostPassages) {
			const auto passage = layer.NearestPassage(shut, walker.position, goal, heldAt);
			if (!passage) {
				return {};
			}
			shut.push_back(*passage);
			const auto route = layer.FindPathWithout(shut, walker.position, goal);
			if (route.empty()) {
				return {};
			}
			if (const auto around = Around(layer, walker, route)) {
				return around;
			}
			heldAt = UpToObstacle(walker, route).back();
		}
		return {};
	}

	std::optional<std::vector<glm::vec3>> Navigation::Around(const NavLayer& layer, const Walker& walker, const std::vector<glm::vec3>& route) const {
		// How much slimmer a walker makes itself where it does not fit. In 10-3 a canister beside a ramp
		// leaves a gap 0.11 too narrow, and that closed the only way between two floors.
		constexpr float squeeze = 0.25f;

		if (const auto around = Detour(layer, mObstacles, walker.position, walker.radius, route).Find()) {
			return around;
		}
		return Detour(layer, mObstacles, walker.position, std::max(walker.radius - squeeze, 0.f), route).Find();
	}

	std::vector<glm::vec3> Navigation::UpToObstacle(const Walker& walker, const std::vector<glm::vec3>& route) const {
		std::vector<glm::vec3> corners;
		auto at = walker.position;
		for (const auto& corner : route) {
			if (const auto contact = mObstacles.FirstContact(at, corner, walker.radius)) {
				corners.push_back(glm::mix(at, corner, contact->fraction));
				break;
			}
			corners.push_back(corner);
			at = corner;
		}
		return corners;
	}

	std::optional<NavLayer::Spot> Navigation::FreeGround(const NavLayer& layer, const glm::vec3& point, float radius, std::optional<uint32_t> island) const {
		const auto nearest = layer.Nearest(mObstacles.PushOut(point, radius), NavLayer::anywhere, island);
		if (!nearest) {
			return nearest;
		}
		// Pushed off the edge of the ground, the nearest ground is in the obstacle again: a tree at the
		// edge held whoever was sent behind it. Then by another of its sides.
		std::optional<NavLayer::Spot> best;
		for (const auto& way : mObstacles.WaysOut(nearest->position, radius)) {
			const auto spot = layer.Nearest(way, NavLayer::anywhere, island);
			const bool isFree = mObstacles.WaysOut(spot->position, radius).empty();
			if (isFree && (!best || glm::distance(point, spot->position) < glm::distance(point, best->position))) {
				best = spot;
			}
		}
		return best ? best : nearest;
	}
}
