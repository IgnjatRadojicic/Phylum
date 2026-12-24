
// Include
#include "levelgeometry.h"
#include "gamefile.h"
#include "spheresweep.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>

namespace {
	// No level comes near these, so a file that does is not one of ours.
	constexpr uint32_t mostPieces = 100'000;
	constexpr uint32_t mostCorners = 0x10000;
	constexpr uint32_t mostTriangles = 1'000'000;

	template<typename T>
	bool ReadInto(std::istream& stream, T* values, size_t count) {
		return static_cast<bool>(stream.read(reinterpret_cast<char*>(values), static_cast<std::streamsize>(count * sizeof(T))));
	}

	bool IsWithin(const glm::vec3& point, const Game::LevelGeometry::Piece& body) {
		return std::ranges::all_of(body.triangles, [&](const auto& triangle) {
			const auto& a = body.corners[triangle[0]];
			return glm::dot(glm::cross(body.corners[triangle[1]] - a, body.corners[triangle[2]] - a), point - a) <= 0;
		});
	}
}

// Game
namespace Game {
	// LevelGeometry
	LevelGeometry::LevelGeometry(std::vector<Piece> pieces) {
		mPieces.reserve(pieces.size());
		for (auto& piece : pieces) {
			if (piece.corners.empty()) {
				continue;
			}
			auto minimum = piece.corners.front();
			auto maximum = minimum;
			for (const auto& corner : piece.corners) {
				minimum = glm::min(minimum, corner);
				maximum = glm::max(maximum, corner);
			}
			mPieces.push_back({ std::move(piece), minimum, maximum });
		}
	}

	bool LevelGeometry::Load(const std::string& levelName) {
		mPieces.clear();
		if (const auto path = GameFile::Find("data/serverdata/walls/" + levelName + ".walls"); !path.empty()) {
			std::ifstream file(path, std::ios::binary);
			if (auto pieces = Read(file)) {
				*this = LevelGeometry(std::move(*pieces));
			}
		}
		if (mPieces.empty()) {
			std::cout << "LevelGeometry: no walls for '" << levelName << "' (scripts/wall_shapes.py)." << std::endl;
		}
		return !mPieces.empty();
	}

	std::optional<std::vector<LevelGeometry::Piece>> LevelGeometry::Read(std::istream& stream) {
		char name[4];
		uint32_t count = 0;
		if (!ReadInto(stream, name, 4) || std::memcmp(name, "WALL", 4) != 0 || !ReadInto(stream, &count, 1) || count > mostPieces) {
			return std::nullopt;
		}

		std::vector<Piece> pieces(count);
		for (auto& piece : pieces) {
			std::array<uint32_t, 3> header {};  // Closed, corners, triangles
			if (!ReadInto(stream, header.data(), header.size()) || header[1] > mostCorners || header[2] > mostTriangles) {
				return std::nullopt;
			}
			piece.isClosed = header[0] != 0;
			piece.corners.resize(header[1]);
			piece.triangles.resize(header[2]);
			if (!ReadInto(stream, piece.corners.data(), piece.corners.size()) || !ReadInto(stream, piece.triangles.data(), piece.triangles.size())) {
				return std::nullopt;
			}
			for (const auto& triangle : piece.triangles) {
				if (std::ranges::any_of(triangle, [&](uint16_t corner) { return corner >= piece.corners.size(); })) {
					return std::nullopt;
				}
			}
		}
		return pieces;
	}

	std::optional<LevelGeometry::Contact> LevelGeometry::Sweep(const glm::vec3& from, const glm::vec3& to, float radius) const {
		const SphereSweep ball(from, to, radius);
		std::optional<Contact> first;
		float progress = 1;
		for (const auto& [piece, minimum, maximum] : mPieces) {
			if (!ball.MayTouch(minimum, maximum, progress)) {
				continue;
			}
			if (piece.isClosed && IsWithin(from, piece)) {
				return Contact { 0, from };
			}
			for (const auto& [a, b, c] : piece.triangles) {
				const auto contact = ball.Touch(piece.corners[a], piece.corners[b], piece.corners[c]);
				if (contact && contact->progress <= progress) {
					progress = contact->progress;
					first = Contact { progress, contact->point };
				}
			}
		}
		return first;
	}

	bool LevelGeometry::IsClear(const glm::vec3& from, const glm::vec3& to, float radius) const {
		const auto contact = Sweep(from, to, radius);
		return !contact || contact->progress <= 0;
	}
}
