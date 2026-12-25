// Include
#include "navlayer.h"

#include <algorithm>
#include <cmath>
#include <queue>

// Game
namespace Game {
	namespace {
		float Cross(const glm::vec2& a, const glm::vec2& b) {
			return a.x * b.y - a.y * b.x;
		}

		// Twice the area of the triangle a, b, c seen from above: positive when c lies left of a to b.
		float Side(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
			return Cross(glm::vec2(b - a), glm::vec2(c - a));
		}

		// Twice the polygon's area seen from above: positive when its corners run counter-clockwise.
		float Area(const NavLayer::Polygon& polygon) {
			float area = 0;
			for (size_t i = 1; i + 1 < polygon.size(); ++i) {
				area += Side(polygon[0].position, polygon[i].position, polygon[i + 1].position);
			}
			return area;
		}

		const NavLayer::Corner& Next(const NavLayer::Polygon& polygon, size_t corner) {
			return polygon[(corner + 1) % polygon.size()];
		}

		float GroundDistance(const glm::vec3& a, const glm::vec3& b) {
			return glm::distance(glm::vec2(a), glm::vec2(b));
		}

		// The height of a polygon's plane at a point: from the triangle of its fan that holds the point,
		// or the nearest one.
		float HeightAt(const NavLayer::Polygon& polygon, const glm::vec2& point) {
			const auto& a = polygon[0].position;
			float height = a.z;
			float leastOutside = std::numeric_limits<float>::max();
			for (size_t i = 1; i + 1 < polygon.size(); ++i) {
				const auto& b = polygon[i].position;
				const auto& c = polygon[i + 1].position;
				const float area = Side(a, b, c);
				if (std::abs(area) < 1e-6f) {
					continue;
				}
				const glm::vec3 at(point, 0.f);
				const float v = Side(a, at, c) / area;
				const float w = Side(a, b, at) / area;
				const float outside = std::max({ -v, -w, v + w - 1, 0.f });
				if (outside < leastOutside) {
					leastOutside = outside;
					height = a.z + v * (b.z - a.z) + w * (c.z - a.z);
				}
			}
			return height;
		}
	}

	NavLayer::NavLayer(std::vector<Polygon> polygons, float radius) : mPolygons(std::move(polygons)), mRadius(radius) {
		mCircles.reserve(mPolygons.size());
		for (auto& polygon : mPolygons) {
			// Every search below counts on corners that run counter-clockwise.
			if (Area(polygon) < 0) {
				std::ranges::reverse(polygon);
				// Reversed, each edge belongs to the corner at its other end.
				const auto first = polygon.front().neighbour;
				for (size_t i = 0; i + 1 < polygon.size(); ++i) {
					polygon[i].neighbour = polygon[i + 1].neighbour;
				}
				polygon.back().neighbour = first;
			}

			Circle circle;
			for (const auto& corner : polygon) {
				circle.center += corner.position / static_cast<float>(polygon.size());
			}
			for (const auto& corner : polygon) {
				circle.radius = std::max(circle.radius, glm::distance(circle.center, corner.position));
			}
			mCircles.push_back(circle);
		}
		FindIslands();
	}

	float NavLayer::GetRadius() const {
		return mRadius;
	}

	std::optional<NavLayer::Spot> NavLayer::Nearest(const glm::vec3& point, float reach, std::optional<uint32_t> island) const {
		std::optional<Spot> nearest;
		float best = reach;
		for (uint32_t i = 0; i < mPolygons.size(); ++i) {
			if ((island && mIslands[i] != *island) || glm::distance(point, mCircles[i].center) - mCircles[i].radius > best) {
				continue;
			}
			const auto closest = ClosestPoint(mPolygons[i], point);
			if (const float distance = glm::distance(point, closest); distance < best || (!nearest && distance <= best)) {
				best = distance;
				nearest = Spot { closest, i, mIslands[i] };
			}
		}
		return nearest;
	}

	glm::vec3 NavLayer::Probe(const Spot& from, const glm::vec3& to) const {
		std::vector<glm::vec3> crossings;
		Trace(from, to, crossings);
		return crossings.back();
	}

	bool NavLayer::IsStraight(const Spot& from, const glm::vec3& to) const {
		std::vector<glm::vec3> crossings;
		// The line is followed across the map only, so it may end on another floor above or below.
		constexpr float sameFloor = 2.f;
		return Trace(from, to, crossings) && std::abs(crossings.back().z - to.z) < sameFloor;
	}

	std::vector<glm::vec3> NavLayer::FindPath(const glm::vec3& from, const glm::vec3& to) const {
		const auto start = Nearest(from);
		if (!start) {
			return {};
		}
		const auto goal = Nearest(to, anywhere, start->island);

		std::vector<glm::vec3> path;
		if (IsStraight(*start, goal->position)) {
			AddLeg(start->position, goal->position, path);
			return path;
		}

		return WalkCorners(*start, PullTight(*start, *goal, FindCorridor(*start, *goal)));
	}

	std::vector<glm::vec3> NavLayer::FindPathWithout(const std::vector<Passage>& shut, const glm::vec3& from, const glm::vec3& to) const {
		const auto start = Nearest(from);
		if (!start) {
			return {};
		}
		const auto goal = Nearest(to, anywhere, start->island);
		const auto corridor = FindCorridor(*start, *goal, shut);
		return corridor.front() == start->polygon ? WalkCorners(*start, PullTight(*start, *goal, corridor)) : std::vector<glm::vec3> {};
	}

	std::optional<NavLayer::Passage> NavLayer::NearestPassage(const std::vector<Passage>& shut, const glm::vec3& from, const glm::vec3& to, const glm::vec3& point) const {
		const auto start = Nearest(from);
		if (!start) {
			return {};
		}
		const auto corridor = FindCorridor(*start, *Nearest(to, anywhere, start->island), shut);
		std::optional<Passage> best;
		float nearest = anywhere;
		for (size_t i = 0; i + 1 < corridor.size(); ++i) {
			const Passage passage { corridor[i], corridor[i + 1] };
			const auto [left, right] = PortalOf(passage);
			const auto edge = right - left;
			const float length = glm::dot(edge, edge);
			const float along = length > 0 ? std::clamp(glm::dot(point - left, edge) / length, 0.f, 1.f) : 0.f;
			if (const float distance = glm::distance(point, left + edge * along); distance < nearest) {
				nearest = distance;
				best = passage;
			}
		}
		return best;
	}

	std::vector<glm::vec3> NavLayer::WalkCorners(const Spot& from, const std::vector<glm::vec3>& corners) const {
		std::vector<glm::vec3> path;
		auto at = from.position;
		for (const auto& corner : corners) {
			AddLeg(at, corner, path);
			at = corner;
		}
		return path;
	}

	bool NavLayer::Trace(const Spot& from, const glm::vec3& to, std::vector<glm::vec3>& crossings) const {
		crossings.clear();
		const glm::vec2 origin(from.position);
		const auto way = glm::vec2(to) - origin;
		uint32_t current = from.polygon;

		// A straight line enters no polygon twice.
		for (size_t steps = 0; steps <= mPolygons.size(); ++steps) {
			const auto& polygon = mPolygons[current];
			float exit = std::numeric_limits<float>::max();
			size_t edge = 0;
			for (size_t i = 0; i < polygon.size(); ++i) {
				const glm::vec2 corner(polygon[i].position);
				const auto along = glm::vec2(Next(polygon, i).position) - corner;
				const glm::vec2 outward(along.y, -along.x);
				const float speed = glm::dot(outward, way);
				if (speed <= 1e-7f) {
					continue;
				}
				if (const float at = glm::dot(outward, corner - origin) / speed; at < exit) {
					exit = at;
					edge = i;
				}
			}

			if (exit >= 1) {
				crossings.emplace_back(glm::vec2(to), HeightAt(polygon, glm::vec2(to)));
				return true;
			}
			const auto point = origin + way * std::max(exit, 0.f);
			crossings.emplace_back(point, HeightAt(polygon, point));
			if (polygon[edge].neighbour == none) {
				return false;
			}
			current = polygon[edge].neighbour;
		}
		return false;
	}

	std::vector<uint32_t> NavLayer::FindCorridor(const Spot& from, const Spot& to, const std::vector<Passage>& shut) const {
		struct Step {
			float cost = std::numeric_limits<float>::max();
			uint32_t previous = none;
			glm::vec3 position {};
		};
		struct Candidate {
			float estimate;
			float cost;
			uint32_t polygon;
			bool operator>(const Candidate& other) const { return estimate > other.estimate; }
		};

		// A*, walking from the middle of one shared edge to the middle of the next.
		std::vector<Step> steps(mPolygons.size());
		std::priority_queue<Candidate, std::vector<Candidate>, std::greater<>> open;
		steps[from.polygon] = { 0, none, from.position };
		open.push({ glm::distance(from.position, to.position), 0, from.polygon });
		while (!open.empty()) {
			const auto next = open.top();
			open.pop();
			if (next.polygon == to.polygon) {
				break;
			}
			const auto step = steps[next.polygon];
			if (next.cost > step.cost) {
				continue;
			}
			const auto& polygon = mPolygons[next.polygon];
			for (size_t i = 0; i < polygon.size(); ++i) {
				const auto neighbour = polygon[i].neighbour;
				if (neighbour == none || std::ranges::find(shut, Passage { next.polygon, neighbour }) != shut.end()) {
					continue;
				}
				const auto middle = (polygon[i].position + Next(polygon, i).position) * 0.5f;
				const float cost = step.cost + glm::distance(step.position, middle);
				if (cost < steps[neighbour].cost) {
					steps[neighbour] = { cost, next.polygon, middle };
					open.push({ cost + glm::distance(middle, to.position), cost, neighbour });
				}
			}
		}

		std::vector<uint32_t> corridor;
		for (uint32_t polygon = to.polygon; polygon != none; polygon = steps[polygon].previous) {
			corridor.push_back(polygon);
		}
		std::ranges::reverse(corridor);
		return corridor;
	}

	NavLayer::Portal NavLayer::PortalOf(const Passage& passage) const {
		const auto& polygon = mPolygons[passage.from];
		const auto edge = std::ranges::find(polygon, passage.to, &Corner::neighbour) - polygon.begin();
		// Counter-clockwise, so walking out through the edge has its start on the right.
		return { Next(polygon, edge).position, polygon[edge].position };
	}

	std::vector<glm::vec3> NavLayer::PullTight(const Spot& from, const Spot& to, const std::vector<uint32_t>& corridor) const {
		std::vector<Portal> portals;
		for (size_t i = 0; i + 1 < corridor.size(); ++i) {
			portals.push_back(PortalOf({ corridor[i], corridor[i + 1] }));
		}
		portals.push_back({ to.position, to.position });

		// The funnel: from the last corner, the narrowest view through all the portals so far. Where a
		// portal lies outside that view, the walk bends around the corner that closed it.
		std::vector<glm::vec3> corners;
		glm::vec3 apex = from.position, left = apex, right = apex;
		size_t leftIndex = 0, rightIndex = 0;
		const auto same = [](const glm::vec3& a, const glm::vec3& b) { return GroundDistance(a, b) < 0.001f; };
		const auto turnAt = [&](const glm::vec3& corner, size_t index, size_t& i) {
			if (corners.empty() || !same(corners.back(), corner)) {
				corners.push_back(corner);
			}
			apex = left = right = corner;
			leftIndex = rightIndex = index;
			i = index;
		};
		for (size_t i = 0; i < portals.size(); ++i) {
			const auto& portal = portals[i];
			if (Side(apex, right, portal.right) >= 0) {
				if (same(apex, right) || Side(apex, left, portal.right) < 0) {
					right = portal.right;
					rightIndex = i;
				} else {
					turnAt(left, leftIndex, i);
					continue;
				}
			}
			if (Side(apex, left, portal.left) <= 0) {
				if (same(apex, left) || Side(apex, right, portal.left) > 0) {
					left = portal.left;
					leftIndex = i;
				} else {
					turnAt(right, rightIndex, i);
					continue;
				}
			}
		}
		if (corners.empty() || !same(corners.back(), to.position)) {
			corners.push_back(to.position);
		}
		return corners;
	}

	void NavLayer::AddLeg(const glm::vec3& from, const glm::vec3& to, std::vector<glm::vec3>& path) const {
		// How far the ground may lie off a straight line before the walk needs a point there.
		constexpr float bend = 0.3f;

		std::vector<glm::vec3> crossings;
		if (const auto start = Nearest(from)) {
			Trace(*start, to, crossings);
		}
		auto last = from;
		for (size_t i = 0; i + 1 < crossings.size(); ++i) {
			const float whole = GroundDistance(last, to);
			const float part = whole > 0 ? GroundDistance(last, crossings[i]) / whole : 0.f;
			if (std::abs(glm::mix(last.z, to.z, part) - crossings[i].z) > bend) {
				path.push_back(crossings[i]);
				last = crossings[i];
			}
		}
		path.push_back(to);
	}

	glm::vec3 NavLayer::ClosestPoint(const Polygon& polygon, const glm::vec3& point) const {
		bool inside = true;
		glm::vec3 closest {};
		float nearest = std::numeric_limits<float>::max();
		for (size_t i = 0; i < polygon.size(); ++i) {
			const auto& a = polygon[i].position;
			const auto& b = Next(polygon, i).position;
			if (Side(a, b, point) >= 0) {
				continue;
			}
			inside = false;
			const glm::vec2 edge(b - a);
			const float length = glm::dot(edge, edge);
			const float along = length > 0 ? std::clamp(glm::dot(glm::vec2(point - a), edge) / length, 0.f, 1.f) : 0.f;
			const auto candidate = glm::mix(a, b, along);
			if (const float distance = GroundDistance(point, candidate); distance < nearest) {
				nearest = distance;
				closest = candidate;
			}
		}
		return inside ? glm::vec3(glm::vec2(point), HeightAt(polygon, glm::vec2(point))) : closest;
	}

	void NavLayer::FindIslands() {
		constexpr uint32_t unknown = none;
		mIslands.assign(mPolygons.size(), unknown);
		uint32_t island = 0;
		for (uint32_t first = 0; first < mPolygons.size(); ++first) {
			if (mIslands[first] != unknown) {
				continue;
			}
			std::vector<uint32_t> open { first };
			mIslands[first] = island;
			while (!open.empty()) {
				const auto polygon = open.back();
				open.pop_back();
				for (const auto& corner : mPolygons[polygon]) {
					if (corner.neighbour != none && mIslands[corner.neighbour] == unknown) {
						mIslands[corner.neighbour] = island;
						open.push_back(corner.neighbour);
					}
				}
			}
			++island;
		}
	}
}
