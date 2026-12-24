// Include
#include "navigation.h"
#include "gamefile.h"

#include <algorithm>
#include <iostream>
#include <limits>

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
		const auto route = layer.FindPath(start->position, FreeGround(layer, to, walker.radius, start->island)->position);
		return mObstacles.IsEmpty() ? route : Detour(layer, walker, route);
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

	std::vector<glm::vec3> Navigation::Detour(const NavLayer& layer, const Walker& walker, const std::vector<glm::vec3>& route) const {
		// More obstacles than this on one way round are taken as a dead end.
		constexpr size_t mostObstacles = 12;

		struct Node {
			glm::vec3 position {};
			float cost = std::numeric_limits<float>::max();
			size_t previous = 0;
			bool visited = false;
		};

		// The obstacles known to be in the way. Their corners, those of the route and its two ends are
		// the places to walk by; a way between two of them that meets another obstacle adds that one.
		std::vector<uint32_t> inTheWay;
		std::optional<std::pair<size_t, float>> firstBlock;
		const auto meet = [&inTheWay](uint32_t id) {
			const bool isNew = std::ranges::find(inTheWay, id) == inTheWay.end();
			if (isNew) {
				inTheWay.push_back(id);
			}
			return isNew;
		};

		auto at = walker.position;
		for (size_t i = 0; i < route.size(); ++i) {
			if (const auto contact = mObstacles.FirstContact(at, route[i], walker.radius)) {
				meet(contact->id);
				if (!firstBlock) {
					firstBlock = { i, contact->fraction };
				}
			}
			at = route[i];
		}
		if (!firstBlock) {
			return route;
		}

		for (bool searchAgain = true; searchAgain && inTheWay.size() <= mostObstacles;) {
			searchAgain = false;
			std::vector<Node> nodes { { walker.position, 0.f }, { route.back() } };
			for (size_t i = 0; i + 1 < route.size(); ++i) {
				nodes.push_back({ route[i] });
			}
			for (const auto id : inTheWay) {
				for (const auto& corner : mObstacles.CornersAround(id, walker.radius)) {
					if (const auto spot = layer.Nearest(corner, 2.f); spot && glm::distance(glm::vec2(spot->position), glm::vec2(corner)) < 0.05f) {
						nodes.push_back({ spot->position });
					}
				}
			}

			while (true) {
				size_t best = nodes.size();
				for (size_t i = 0; i < nodes.size(); ++i) {
					if (!nodes[i].visited && nodes[i].cost < std::numeric_limits<float>::max() && (best == nodes.size() || nodes[i].cost < nodes[best].cost)) {
						best = i;
					}
				}
				if (best == nodes.size()) {
					break;
				}
				if (best == 1) {
					std::vector<glm::vec3> corners;
					for (size_t i = 1; i != 0; i = nodes[i].previous) {
						corners.push_back(nodes[i].position);
					}
					std::ranges::reverse(corners);
					return corners;
				}
				nodes[best].visited = true;
				const auto spot = layer.Nearest(nodes[best].position);
				for (size_t i = 1; i < nodes.size(); ++i) {
					const float cost = nodes[best].cost + glm::distance(nodes[best].position, nodes[i].position);
					if (nodes[i].visited || cost >= nodes[i].cost || !layer.IsStraight(*spot, nodes[i].position)) {
						continue;
					}
					if (const auto contact = mObstacles.FirstContact(nodes[best].position, nodes[i].position, walker.radius)) {
						searchAgain |= meet(contact->id);
						continue;
					}
					nodes[i].cost = cost;
					nodes[i].previous = best;
				}
			}
		}

		// No way round: up to the first obstacle on the straight route.
		const auto [leg, fraction] = *firstBlock;
		std::vector<glm::vec3> corners(route.begin(), route.begin() + leg);
		const auto from = leg > 0 ? route[leg - 1] : walker.position;
		corners.push_back(glm::mix(from, route[leg], fraction));
		return corners;
	}
}
