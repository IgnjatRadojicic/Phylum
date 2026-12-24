// Include
#include "spawnpoints.h"

#include <algorithm>
#include <set>
#include <utility>

// Game
namespace {
	// Approximate. A level's alternatives for one fight have from 1 to 12 points, all about this close.
	constexpr float oneFightRadius = 20.f;
}

namespace Game {
	void SpawnPoints::Add(Point point) {
		if (point.kind == Kind::Wanderer) {
			mSectionMarks.push_back(point);
		}
		mPoints.push_back(std::move(point));
	}

	void SpawnPoints::RemoveSetsTouching(const glm::vec3& center, float radius) {
		std::set<std::string> removed;
		for (const auto& point : mPoints) {
			if (point.kind == Kind::Spike && glm::distance(point.position, center) < radius + point.radius) {
				removed.insert(point.markerSet);
			}
		}
		std::erase_if(mPoints, [&removed](const Point& point) { return removed.contains(point.markerSet); });
	}

	EnemyRoster::Section SpawnPoints::SectionAt(const glm::vec3& position) const {
		const auto nearest = std::ranges::min_element(mSectionMarks, {}, [&position](const Point& mark) {
			return glm::distance(position, mark.position);
		});
		return nearest != mSectionMarks.end() ? nearest->section : EnemyRoster::Section::Any;
	}

	std::vector<SpawnPoints::Point> SpawnPoints::Take(const glm::vec3& hero, float radius) {
		const auto near = std::partition(mPoints.begin(), mPoints.end(), [&](const Point& point) {
			return glm::distance(point.position, hero) > radius;
		});
		std::vector<Point> reached(near, mPoints.end());
		mPoints.erase(near, mPoints.end());
		std::ranges::sort(reached, {}, [&hero](const Point& point) { return glm::distance(point.position, hero); });

		std::vector<Point> taken;
		for (const auto& point : reached) {
			const auto sameFight = [&point](const Point& other) {
				return point.kind == Kind::Spike && other.kind == Kind::Spike
					&& glm::distance(point.position, other.position) <= oneFightRadius;
			};
			if (std::ranges::none_of(taken, sameFight)) {
				taken.push_back(point);
				std::erase_if(mPoints, sameFight);
			}
		}
		return taken;
	}
}
