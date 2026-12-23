// Include
#include "spawnpoints.h"

#include <algorithm>
#include <cctype>
#include <string>

// Game
namespace {
	// Approximate. A level's alternatives for one fight have from 1 to 12 points, all about this close.
	constexpr float oneFightRadius = 20.f;
}

namespace Game {
	void SpawnPoints::Add(std::string_view markerSet, Kind kind, const glm::vec3& position) {
		const auto section = SectionOf(markerSet);
		mPoints.push_back({ position, kind, section.value_or(EnemyRoster::Section::Any) });
		if (section && kind == Kind::Wanderer) {
			mSectionMarks.push_back(mPoints.back());
		}
	}

	void SpawnPoints::FillSections() {
		for (auto& point : mPoints) {
			if (point.section == EnemyRoster::Section::Any) {
				point.section = SectionAt(point.position);
			}
		}
	}

	void SpawnPoints::RemoveWithin(const TriggerArea& area) {
		std::erase_if(mPoints, [&area](const Point& point) { return area.Touches(point.position, 0.f); });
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

	std::optional<EnemyRoster::Section> SpawnPoints::SectionOf(std::string_view markerSet) {
		std::string name(markerSet);
		std::ranges::transform(name, name.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });

		// "wandererA", "Wanderers_A" and "SpikeB2c". In "Spike_8c" the letter is an alternative, not a section.
		for (const std::string_view kind : { "wanderers_", "wanderer", "spike" }) {
			if (const auto at = name.find(kind); at != std::string::npos && at + kind.size() < name.size()) {
				switch (name[at + kind.size()]) {
					case 'a': return EnemyRoster::Section::A;
					case 'b': return EnemyRoster::Section::B;
					case 'c': return EnemyRoster::Section::C;
					default: break;
				}
			}
		}
		return {};
	}
}
