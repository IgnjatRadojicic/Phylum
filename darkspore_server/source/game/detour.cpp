// Include
#include "detour.h"

#include <algorithm>
#include <limits>

// Game
namespace Game {
	Detour::Detour(const NavLayer& layer, const Obstacles& obstacles, const glm::vec3& from, float radius, const std::vector<glm::vec3>& route) :
		mLayer(layer),
		mObstacles(obstacles),
		mRadius(radius),
		mGoal(route.size())
	{
		AddPlace(from, mLayer.Nearest(from).value());
		auto at = from;
		for (const auto& corner : route) {
			AddPlace(corner, mLayer.Nearest(corner).value());
			if (const auto contact = mObstacles.FirstContact(at, corner, mRadius)) {
				Meet(*contact, at, corner);
			}
			at = corner;
		}
	}

	std::optional<std::vector<glm::vec3>> Detour::Find() {
		// More obstacles than this on one way round are taken as a dead end.
		constexpr size_t mostObstacles = 12;

		size_t known = 0;
		do {
			for (; known < mInTheWay.size(); ++known) {
				AddCornersOf(mInTheWay[known]);
			}
			if (auto corners = FindShortest()) {
				return corners;
			}
		} while (known < mInTheWay.size() && mInTheWay.size() <= mostObstacles);
		return {};
	}

	void Detour::AddPlace(const glm::vec3& position, const NavLayer::Spot& ground) {
		mPlaces.push_back({ position, ground });
		for (auto& legs : mLegs) {
			legs.push_back(Leg::Unknown);
		}
		mLegs.emplace_back(mPlaces.size(), Leg::Unknown);
	}

	void Detour::AddCornersOf(const Obstacle& obstacle) {
		for (const auto& corner : mObstacles.CornersAround(obstacle.id, mRadius, obstacle.height)) {
			const auto spot = mLayer.Nearest(corner, 2.f);
			if (spot && glm::distance(glm::vec2(spot->position), glm::vec2(corner)) < 0.05f) {
				AddPlace(spot->position, *spot);
			}
		}
	}

	void Detour::Meet(const Obstacles::Contact& contact, const glm::vec3& from, const glm::vec3& to) {
		if (std::ranges::find(mInTheWay, contact.id, &Obstacle::id) == mInTheWay.end()) {
			mInTheWay.push_back({ contact.id, glm::mix(from.z, to.z, contact.fraction) });
		}
	}

	bool Detour::IsOpen(size_t from, size_t to) {
		if (mLegs[from][to] == Leg::Unknown) {
			mLegs[from][to] = Test(from, to) ? Leg::Open : Leg::Blocked;
		}
		return mLegs[from][to] == Leg::Open;
	}

	bool Detour::Test(size_t from, size_t to) {
		const auto& start = mPlaces[from];
		const auto& end = mPlaces[to].position;
		// The route's own legs are known to be good ground. They run along its edges, where asking again
		// can fail by a hair.
		const bool isOfRoute = from + 1 == to && to <= mGoal;
		if (!isOfRoute && !mLayer.IsStraight(start.ground, end)) {
			return false;
		}
		const auto contact = mObstacles.FirstContact(start.position, end, mRadius);
		if (contact) {
			Meet(*contact, start.position, end);
		}
		return !contact;
	}

	std::optional<std::vector<glm::vec3>> Detour::FindShortest() {
		struct Step {
			float cost = std::numeric_limits<float>::max();
			size_t previous = 0;
			bool visited = false;
		};

		std::vector<Step> steps(mPlaces.size());
		steps[0].cost = 0;
		while (true) {
			const auto next = std::ranges::min_element(steps, {}, [](const Step& step) {
				return step.visited ? std::numeric_limits<float>::max() : step.cost;
			});
			if (next->visited || next->cost == std::numeric_limits<float>::max()) {
				return {};
			}
			const size_t best = next - steps.begin();
			if (best == mGoal) {
				break;
			}
			next->visited = true;
			for (size_t i = 1; i < steps.size(); ++i) {
				const float cost = next->cost + glm::distance(mPlaces[best].position, mPlaces[i].position);
				if (!steps[i].visited && cost < steps[i].cost && IsOpen(best, i)) {
					steps[i].cost = cost;
					steps[i].previous = best;
				}
			}
		}

		std::vector<glm::vec3> corners;
		for (size_t i = mGoal; i != 0; i = steps[i].previous) {
			corners.push_back(mPlaces[i].position);
		}
		std::ranges::reverse(corners);
		return corners;
	}
}
