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

		bool IsLevelWith(const Obstacles::Box& box, float low, float high) {
			return high >= box.position.z + box.min.z - heightRoom && low <= box.position.z + box.max.z + heightRoom;
		}

		// How far outside the box a point lies, along the axis it is farthest out on. Negative inside.
		float Outside(const Obstacles::Box& box, const glm::vec2& point) {
			return std::max({ box.min.x - point.x, point.x - box.max.x, box.min.y - point.y, point.y - box.max.y });
		}

		// How far along a straight way, from 0 to 1, it comes into the box made larger by this much.
		std::optional<float> Entry(const Obstacles::Box& box, const glm::vec2& start, const glm::vec2& end, float grow) {
			float enter = 0, leave = 1;
			for (int axis = 0; axis < 2; ++axis) {
				const float low = box.min[axis] - grow, high = box.max[axis] + grow;
				const float way = end[axis] - start[axis];
				if (std::abs(way) < 1e-6f) {
					if (start[axis] <= low || start[axis] >= high) {
						return {};
					}
					continue;
				}
				const auto [near, far] = std::minmax({ (low - start[axis]) / way, (high - start[axis]) / way });
				enter = std::max(enter, near);
				leave = std::min(leave, far);
			}
			return enter < leave ? std::optional(enter) : std::nullopt;
		}
	}

	Obstacles::Placed::Placed(const Box& box) :
		Box(box),
		facing(std::cos(turn), std::sin(turn)),
		reach(glm::length(glm::max(glm::abs(glm::vec2(min)), glm::abs(glm::vec2(max))))) {}

	glm::vec2 Obstacles::Placed::ToBox(const glm::vec3& point) const {
		const glm::vec2 offset(point - position);
		return { offset.x * facing.x + offset.y * facing.y, offset.y * facing.x - offset.x * facing.y };
	}

	glm::vec3 Obstacles::Placed::FromBox(const glm::vec2& point, float height) const {
		return { position.x + point.x * facing.x - point.y * facing.y, position.y + point.x * facing.y + point.y * facing.x, height };
	}

	bool Obstacles::Placed::IsFarFrom(const glm::vec3& from, const glm::vec3& to, float distance) const {
		const glm::vec2 way(to - from), offset(position - from);
		const float length = glm::dot(way, way);
		const auto nearest = offset - way * (length > 0 ? std::clamp(glm::dot(offset, way) / length, 0.f, 1.f) : 0.f);
		// The corner of a box kept this far away lies farther out than its sides.
		const float farthest = reach + distance * 1.5f;
		return glm::dot(nearest, nearest) > farthest * farthest;
	}

	void Obstacles::Set(uint32_t id, const Box& box) {
		mBoxes.insert_or_assign(id, Placed(box));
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
			if (box.IsFarFrom(from, to, radius) || !IsLevelWith(box, std::min(from.z, to.z), std::max(from.z, to.z))) {
				continue;
			}
			const auto start = box.ToBox(from);
			const auto end = box.ToBox(to);
			// Closing in on the box is only allowed as far as the end stands clear of it. One inside is no
			// place to stop: a corner of the map that lies in a shut gate would lead through it.
			const float clearance = Outside(box, end) < 0 ? radius : Outside(box, end);
			const float distance = std::min({ radius, Outside(box, start), clearance });
			// Something already inside the box walks out of it freely.
			if (Outside(box, start) < 0) {
				continue;
			}

			if (!Entry(box, start, end, distance - gap * 0.5f)) {
				continue;
			}
			// Held at the whole distance: with the gap taken off, each new way let it a little closer, until
			// enemies stood inside a barricade and walked out of its other side.
			const float enter = Entry(box, start, end, distance).value_or(0.f);
			if (!first || enter < first->fraction) {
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
			const auto local = box.ToBox(point);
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
				ways.push_back(box.FromBox(side, point.z));
			}
			return ways;
		}
		return {};
	}

	std::array<glm::vec3, 4> Obstacles::CornersAround(uint32_t id, float radius, float height) const {
		const auto& box = mBoxes.at(id);
		const float grow = radius + gap;
		const auto low = glm::vec2(box.min) - grow;
		const auto high = glm::vec2(box.max) + grow;
		return { box.FromBox(low, height), box.FromBox({ high.x, low.y }, height), box.FromBox(high, height), box.FromBox({ low.x, high.y }, height) };
	}
}
