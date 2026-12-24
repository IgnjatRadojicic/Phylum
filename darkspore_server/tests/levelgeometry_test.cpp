
#include <doctest/doctest.h>

#include "game/levelgeometry.h"

#include <sstream>

using Game::LevelGeometry;

namespace {
	// A block two wide and two high, with its middle at a height of 1.
	LevelGeometry::Piece Block(float x, float y = 0) {
		LevelGeometry::Piece block { true, {}, {} };
		for (int corner = 0; corner < 8; ++corner) {
			block.corners.emplace_back(x + (corner & 1 ? 1 : -1), y + (corner & 2 ? 1 : -1), corner & 4 ? 2 : 0);
		}
		block.triangles = {
			{ 0, 2, 1 }, { 1, 2, 3 }, { 4, 5, 6 }, { 5, 7, 6 },  // Bottom and top
			{ 0, 1, 4 }, { 1, 5, 4 }, { 2, 6, 3 }, { 3, 6, 7 },  // Front and back
			{ 0, 4, 2 }, { 2, 4, 6 }, { 1, 3, 5 }, { 3, 7, 5 },  // Left and right
		};
		return block;
	}

	LevelGeometry::Piece Ground() {
		return { false, { { -50, -50, 0 }, { 50, -50, 0 }, { 0, 50, 0 } }, { { 0, 1, 2 } } };
	}

	template<typename T>
	void Append(std::string& out, const T& value) {
		out.append(reinterpret_cast<const char*>(&value), sizeof(value));
	}

	std::string FileWith(uint32_t lastCorner) {
		std::string file = "WALL";
		for (const uint32_t number : { 1u, 1u, 3u, 1u }) {
			Append(file, number);
		}
		for (const auto& corner : { glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(0, 1, 0) }) {
			Append(file, corner);
		}
		for (const uint32_t corner : { 0u, 1u, lastCorner }) {
			Append(file, static_cast<uint16_t>(corner));
		}
		return file;
	}
}

TEST_CASE("a shot stops at the nearest wall, whatever their order") {
	const auto contact = LevelGeometry({ Block(20), Block(8), Block(14) }).Sweep({ 0, 0, 1 }, { 30, 0, 1 }, 0.25f);
	REQUIRE(contact.has_value());
	CHECK(contact->point.x == doctest::Approx(7));
}

TEST_CASE("a shot flies past and over a wall") {
	const LevelGeometry level({ Block(8), Ground() });
	CHECK_FALSE(level.Sweep({ 0, 3, 1 }, { 30, 3, 1 }, 0.25f).has_value());
	CHECK_FALSE(level.Sweep({ 0, 0, 3 }, { 30, 0, 3 }, 0.25f).has_value());
}

TEST_CASE("a shot from above lands on the ground") {
	const auto contact = LevelGeometry({ Block(8), Ground() }).Sweep({ 0, 0, 20 }, { 0, 0, -10 }, 0.25f);
	REQUIRE(contact.has_value());
	CHECK(contact->point.z == doctest::Approx(0));
}

TEST_CASE("a shot that starts inside a wall goes nowhere") {
	const auto contact = LevelGeometry({ Block(0) }).Sweep({ 0, 0, 1 }, { 30, 0, 1 }, 0.25f);
	REQUIRE(contact.has_value());
	CHECK(contact->progress == 0);
	CHECK(contact->point.x == doctest::Approx(0));
}

TEST_CASE("a wall between two creatures blocks the sight, one they stand against does not") {
	const LevelGeometry level({ Block(8) });
	CHECK_FALSE(level.IsClear({ 0, 0, 1 }, { 16, 0, 1 }, 0.5f));
	CHECK(level.IsClear({ 0, 0, 1 }, { 5, 0, 1 }, 0.5f));
	CHECK(level.IsClear({ 6.6f, 0, 1 }, { 0, 0, 1 }, 0.5f));
}

TEST_CASE("a level without shapes has nothing in the way") {
	CHECK_FALSE(LevelGeometry().Sweep({ 0, 0, 1 }, { 30, 0, 1 }, 0.25f).has_value());
}

TEST_CASE("the shapes are read from a file") {
	std::istringstream file(FileWith(2));
	const auto pieces = LevelGeometry::Read(file);
	REQUIRE(pieces.has_value());
	REQUIRE(pieces->size() == 1);
	CHECK(pieces->front().isClosed);
	CHECK(pieces->front().corners[2].y == 1);
	CHECK(pieces->front().triangles[0][1] == 1);
}

TEST_CASE("a file that is cut off or points to no corner is refused") {
	std::istringstream wrongCorner(FileWith(3));
	CHECK_FALSE(LevelGeometry::Read(wrongCorner).has_value());
	std::istringstream cutOff(FileWith(2).substr(0, 40));
	CHECK_FALSE(LevelGeometry::Read(cutOff).has_value());
	std::istringstream otherFile("something else");
	CHECK_FALSE(LevelGeometry::Read(otherFile).has_value());
}
