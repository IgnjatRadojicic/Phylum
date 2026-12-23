#include <doctest/doctest.h>

#include "game/navlayer.h"
#include "game/navmesh.h"

#include <algorithm>
#include <array>
#include <map>
#include <string>

using namespace Game;

// Ground made of 10 by 10 squares, one for each letter that is not a dot. Rows go north to south, so
// the last row starts at y = 0. Its height is the letter: a is 0, b is 1 and so on.
static NavLayer Squares(const std::vector<std::string>& rows) {
	std::map<std::pair<int, int>, uint32_t> indexes;
	const int height = static_cast<int>(rows.size());
	const int width = static_cast<int>(rows[0].size());
	const auto isGround = [&](int x, int y) {
		return x >= 0 && y >= 0 && x < width && y < height && rows[height - 1 - y][x] != '.';
	};
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			if (isGround(x, y)) { indexes.emplace(std::pair(x, y), static_cast<uint32_t>(indexes.size())); }
		}
	}
	std::vector<NavLayer::Polygon> polygons(indexes.size());
	for (const auto& [at, index] : indexes) {
		const auto [x, y] = at;
		const auto neighbour = [&](int nx, int ny) { return isGround(nx, ny) ? indexes.at({ nx, ny }) : NavLayer::none; };
		const float z = static_cast<float>(rows[height - 1 - y][x] - 'a');
		const float left = x * 10.f, bottom = y * 10.f;
		polygons[index] = {
			{ { left, bottom, z }, neighbour(x, y - 1) }, { { left + 10, bottom, z }, neighbour(x + 1, y) },
			{ { left + 10, bottom + 10, z }, neighbour(x, y + 1) }, { { left, bottom + 10, z }, neighbour(x - 1, y) }
		};
	}
	return NavLayer(std::move(polygons), 1);
}

static bool Near(const glm::vec3& a, const glm::vec3& b) {
	return glm::distance(a, b) < 0.01f;
}

TEST_CASE("the nearest ground is the point itself on the ground, else the closest edge") {
	const auto layer = Squares({ "aa" });
	CHECK(Near(layer.Nearest({ 5, 5, 3 })->position, { 5, 5, 0 }));
	CHECK(Near(layer.Nearest({ 25, 5, 0 })->position, { 20, 5, 0 }));
	CHECK_FALSE(layer.Nearest({ 25, 5, 0 }, 4));
}

TEST_CASE("a probe stops where the ground ends") {
	const auto layer = Squares({ "aa." });
	const auto start = *layer.Nearest({ 5, 5, 0 });
	CHECK(Near(layer.Probe(start, { 15, 5, 0 }), { 15, 5, 0 }));
	CHECK(Near(layer.Probe(start, { 28, 5, 0 }), { 20, 5, 0 }));
}

TEST_CASE("a walk in sight of its goal goes straight there") {
	const auto layer = Squares({ "aaa", "aaa" });
	const auto path = layer.FindPath({ 2, 2, 0 }, { 28, 18, 0 });
	REQUIRE(path.size() == 1);
	CHECK(Near(path[0], { 28, 18, 0 }));
}

TEST_CASE("a walk bends around a hole at its corners") {
	const auto layer = Squares({ "aaa", "a.a", "a.a" });
	const auto path = layer.FindPath({ 5, 5, 0 }, { 25, 5, 0 });
	REQUIRE(path.size() == 3);
	CHECK(Near(path[0], { 10, 20, 0 }));
	CHECK(Near(path[1], { 20, 20, 0 }));
	CHECK(Near(path[2], { 25, 5, 0 }));

	// And the other way round.
	const auto back = layer.FindPath({ 25, 5, 0 }, { 5, 5, 0 });
	REQUIRE(back.size() == 3);
	CHECK(Near(back[0], { 20, 20, 0 }));
	CHECK(Near(back[1], { 10, 20, 0 }));
}

TEST_CASE("it takes the shorter way round") {
	const auto layer = Squares({ "aaaaa", "a.a.a", "a...a", "aaaaa" });
	const auto path = layer.FindPath({ 5, 12, 0 }, { 45, 12, 0 });
	REQUIRE(path.size() == 3);
	CHECK(Near(path[0], { 10, 10, 0 }));
	CHECK(Near(path[1], { 40, 10, 0 }));
}

TEST_CASE("a goal on another island is walked to as near as the ground allows") {
	const auto layer = Squares({ "aa.a" });
	const auto path = layer.FindPath({ 5, 5, 0 }, { 35, 5, 0 });
	REQUIRE(path.size() == 1);
	CHECK(Near(path[0], { 20, 5, 0 }));
}

TEST_CASE("a walk over uneven ground follows its height") {
	const auto layer = Squares({ "ada" });
	const auto path = layer.FindPath({ 5, 5, 0 }, { 25, 5, 0 });
	CHECK(path.size() > 1);
	CHECK(Near(path.back(), { 25, 5, 0 }));
}

TEST_CASE("a place overhead is walked to by the way up, not straight") {
	// Four squares round a corner, each 5 higher than the last, and a fifth above the first.
	const auto square = [](float left, float bottom, float z, std::array<uint32_t, 4> neighbours) {
		return NavLayer::Polygon {
			{ { left, bottom, z }, neighbours[0] }, { { left + 10, bottom, z }, neighbours[1] },
			{ { left + 10, bottom + 10, z }, neighbours[2] }, { { left, bottom + 10, z }, neighbours[3] }
		};
	};
	constexpr auto none = NavLayer::none;
	const NavLayer layer({
		square(0, 0, 0, { none, 1, none, none }), square(10, 0, 5, { none, none, 2, 0 }), square(10, 10, 10, { 1, none, none, 3 }),
		square(0, 10, 15, { 4, 2, none, none }), square(0, 0, 20, { none, none, 3, none })
	}, 1);

	const auto path = layer.FindPath({ 5, 5, 0 }, { 5, 5, 20 });
	CHECK(Near(path.back(), { 5, 5, 20 }));
	CHECK(std::ranges::any_of(path, [](const glm::vec3& corner) { return corner.x >= 10; }));
	CHECK_FALSE(layer.IsStraight(*layer.Nearest({ 5, 5, 0 }), { 5, 5, 20 }));
}

TEST_CASE("corners may run either way around") {
	std::vector<NavLayer::Polygon> clockwise {
		{ { { 0, 0, 0 }, NavLayer::none }, { { 0, 10, 0 }, NavLayer::none }, { { 10, 10, 0 }, 1 }, { { 10, 0, 0 }, NavLayer::none } },
		{ { { 10, 0, 0 }, 0 }, { { 10, 10, 0 }, NavLayer::none }, { { 20, 10, 0 }, NavLayer::none }, { { 20, 0, 0 }, NavLayer::none } }
	};
	const NavLayer layer(std::move(clockwise), 1);
	CHECK(Near(layer.Probe(*layer.Nearest({ 5, 5, 0 }), { 18, 5, 0 }), { 18, 5, 0 }));
	CHECK(Near(layer.Probe(*layer.Nearest({ 5, 5, 0 }), { 5, 18, 0 }), { 5, 10, 0 }));
}

TEST_CASE("a creature gets the narrowest layer it fits on") {
	std::vector<NavLayer> layers;
	for (const float radius : { 0.7f, 1.2f, 3.9f }) {
		layers.emplace_back(std::vector<NavLayer::Polygon> {}, radius);
	}
	const NavMesh mesh(std::move(layers));
	CHECK(mesh.LayerFor(0.5f).GetRadius() == 0.7f);
	CHECK(mesh.LayerFor(1).GetRadius() == 1.2f);
	CHECK(mesh.LayerFor(9).GetRadius() == 3.9f);
	CHECK(mesh.CommonLayer().GetRadius() == 1.2f);
}

TEST_CASE("a broken map is no map") {
	const std::vector<uint8_t> cut(0x40, 1);
	CHECK_FALSE(NavMesh::Parse(cut));
	CHECK_FALSE(NavMesh::Parse({}));
}
