// Include
#include "obstacles.h"

#include <algorithm>
#include <cmath>

// Game
namespace Game {
	namespace {
		// Room above and below the ground that still counts as standing at the box: the map's height is
		// off by up to about a unit, and a creature is taller than a low box.
		constexpr float heightRoom = 2.f;
		// Kept free between a walk and the edge it passes, so a walk along an edge does not count as in it.
		constexpr float gap = 0.05f;

		glm::vec2 Rotate(const glm::vec2& vector, float angle) {
			const float cosine = std::cos(angle), sine = std::sin(angle);
			return { vector.x * cosine - vector.y * sine, vector.x * sine + vector.y * cosine };
		}

		glm::vec2 ToBox(const Obstacles::Box& box, const glm::vec3& point) {
			return Rotate(glm::vec2(point - box.position), -box.turn);
		}

		glm::vec3 FromBox(const Obstacles::Box& box, const glm::vec2& point, float height) {
			return glm::vec3(glm::vec2(box.position) + Rotate(point, box.turn), height);
		}

		bool IsLevelWith(const Obstacles::Box& box, float low, float high) {
			return high >= box.position.z + box.min.z - heightRoom && low <= box.position.z + box.max.z + heightRoom;
		}

		// How far outside the box a point lies, along the axis it is farthest out on. Negative inside.
		float Outside(const Obstacles::Box& box, const glm::vec2& point) {
			return std::max({ box.min.x - point.x, point.x - box.max.x, box.min.y - point.y, point.y - box.max.y });
		}
	}

	void Obstacles::Set(uint32_t id, const Box& box) {
		mBoxes[id] = box;
	}

	void Obstacles::Remove(uint32_t id) {
		mBoxes.erase(id);
	}

	bool Obstacles::IsEmpty() const {
		return mBoxes.empty();
	}

	std::optional<Obstacles::Contact> Obstacles::FirstContact(const glm::vec3& from, const glm::vec3& to, float radius) const {
		std::optional<Contact> first;
		for (const auto& [id, box] : mBoxes) {
			if (!IsLevelWith(box, std::min(from.z, to.z), std::max(from.z, to.z))) {
				continue;
			}
			const auto start = ToBox(box, from);
			const auto end = ToBox(box, to);
			// Closing in on the box is only allowed as far as the end stands clear of it. One inside is no
			// place to stop: a corner of the map that lies in a shut gate would lead through it.
			const float clearance = Outside(box, end) < 0 ? radius : Outside(box, end);
			const float grow = std::min({ radius, Outside(box, start), clearance }) - gap * 0.5f;
			// Something already inside the box walks out of it freely.
			if (Outside(box, start) < 0) {
				continue;
			}

			float enter = 0, leave = 1;
			for (int axis = 0; axis < 2; ++axis) {
				const float low = box.min[axis] - grow, high = box.max[axis] + grow;
				const float way = end[axis] - start[axis];
				if (std::abs(way) < 1e-6f) {
					if (start[axis] <= low || start[axis] >= high) {
						enter = 2;
					}
					continue;
				}
				const auto [near, far] = std::minmax({ (low - start[axis]) / way, (high - start[axis]) / way });
				enter = std::max(enter, near);
				leave = std::min(leave, far);
			}
			if (enter < leave && (!first || enter < first->fraction)) {
				first = Contact { id, enter };
			}
		}
		return first;
	}

	glm::vec3 Obstacles::PushOut(const glm::vec3& point, float radius) const {
		const auto ways = WaysOut(point, radius);
		return ways.empty() ? point : ways.front();
	}

	std::vector<glm::vec3> Obstacles::WaysOut(const glm::vec3& point, float radius) const {
		for (const auto& [id, box] : mBoxes) {
			const auto local = ToBox(box, point);
			if (!IsLevelWith(box, point.z, point.z) || Outside(box, local) >= radius) {
				continue;
			}
			const float grow = radius + gap;
			std::array<glm::vec2, 4> sides {
				glm::vec2 { box.min.x - grow, local.y }, { box.max.x + grow, local.y }, { local.x, box.min.y - grow }, { local.x, box.max.y + grow }
			};
			std::ranges::stable_sort(sides, {}, [&local](const glm::vec2& side) { return glm::distance(side, local); });

			std::vector<glm::vec3> ways;
			for (const auto& side : sides) {
				ways.push_back(FromBox(box, side, point.z));
			}
			return ways;
		}
		return {};
	}

	std::array<glm::vec3, 4> Obstacles::CornersAround(uint32_t id, float radius) const {
		const auto& box = mBoxes.at(id);
		const float grow = radius + gap;
		const auto low = glm::vec2(box.min) - grow;
		const auto high = glm::vec2(box.max) + grow;
		const float height = box.position.z;
		return { FromBox(box, low, height), FromBox(box, { high.x, low.y }, height), FromBox(box, high, height), FromBox(box, { low.x, high.y }, height) };
	}
}
