
// Include
#include "spheresweep.h"
#include "boxentry.h"

#include <cmath>

namespace {
	bool IsInside(const glm::vec3& point, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& normal) {
		return glm::dot(glm::cross(b - a, point - a), normal) >= 0
			&& glm::dot(glm::cross(c - b, point - b), normal) >= 0
			&& glm::dot(glm::cross(a - c, point - c), normal) >= 0;
	}

	// The first solution from 0 to 1 of a t^2 + 2 half t + c = 0, where c is not above 0 at the start of a contact.
	std::optional<float> FirstContact(float a, float half, float c) {
		if (c <= 0) {
			return 0.f;
		}
		const float inside = half * half - a * c;
		if (a <= 0 || half >= 0 || inside < 0) {
			return std::nullopt;
		}
		const float progress = (-half - std::sqrt(inside)) / a;
		return progress <= 1 ? std::optional(progress) : std::nullopt;
	}
}

// Game
namespace Game {
	// SphereSweep
	SphereSweep::SphereSweep(const glm::vec3& from, const glm::vec3& to, float radius) : mFrom(from), mPath(to - from), mRadius(radius) {}

	std::optional<SphereSweep::Contact> SphereSweep::Touch(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) const {
		auto first = TouchFace(a, b, c);
		if (first || mRadius <= 0) {
			return first;  // Nothing of a triangle is touched before its face is, if the face is touched
		}

		for (const auto& contact : { TouchEdge(a, b), TouchEdge(b, c), TouchEdge(c, a), TouchCorner(a), TouchCorner(b), TouchCorner(c) }) {
			if (contact && (!first || contact->progress < first->progress)) {
				first = contact;
			}
		}
		return first;
	}

	bool SphereSweep::MayTouch(const glm::vec3& minimum, const glm::vec3& maximum, float progress) const {
		const auto entry = FindBoxEntry(mFrom, mPath, minimum - mRadius, maximum + mRadius);
		return entry && *entry <= progress;
	}

	std::optional<SphereSweep::Contact> SphereSweep::TouchFace(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) const {
		const auto across = glm::cross(b - a, c - a);
		const float size = glm::length(across);
		if (size <= 0) {
			return std::nullopt;
		}

		const auto normal = across / size;
		const float height = glm::dot(mFrom - a, normal);
		const float side = height < 0 ? -1.f : 1.f;
		const float approach = -glm::dot(mPath, normal) * side;
		const float gap = height * side - mRadius;
		if (gap > 0 && (approach <= 0 || gap > approach)) {
			return std::nullopt;
		}

		const float progress = gap > 0 ? gap / approach : 0;
		const auto centre = mFrom + mPath * progress;
		const auto point = centre - normal * glm::dot(centre - a, normal);
		return IsInside(point, a, b, c, normal) ? std::optional(Contact { progress, point }) : std::nullopt;
	}

	std::optional<SphereSweep::Contact> SphereSweep::TouchEdge(const glm::vec3& a, const glm::vec3& b) const {
		const auto along = b - a;
		const float size = glm::dot(along, along);
		if (size <= 0) {
			return std::nullopt;
		}

		// Seen along the edge it is a point, and the ball a circle.
		const auto offset = mFrom - a;
		const auto from = offset - along * (glm::dot(offset, along) / size);
		const auto path = mPath - along * (glm::dot(mPath, along) / size);
		const auto progress = FirstContact(glm::dot(path, path), glm::dot(from, path), glm::dot(from, from) - mRadius * mRadius);
		if (!progress) {
			return std::nullopt;
		}

		const float place = glm::dot(offset + mPath * *progress, along) / size;
		return place >= 0 && place <= 1 ? std::optional(Contact { *progress, a + along * place }) : std::nullopt;
	}

	std::optional<SphereSweep::Contact> SphereSweep::TouchCorner(const glm::vec3& corner) const {
		const auto from = mFrom - corner;
		const auto progress = FirstContact(glm::dot(mPath, mPath), glm::dot(from, mPath), glm::dot(from, from) - mRadius * mRadius);
		return progress ? std::optional(Contact { *progress, corner }) : std::nullopt;
	}
}
