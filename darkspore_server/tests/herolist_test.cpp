
// Include
#include <doctest/doctest.h>

#include "sporenet/herolist.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <set>

namespace {
	struct Folder {
		std::filesystem::path path = std::filesystem::temp_directory_path() / "recap_herolist_test";
		Folder() { std::filesystem::remove_all(path); std::filesystem::create_directories(path); }
		~Folder() { std::filesystem::remove_all(path); }

		void Write(const std::string& id, const std::string& content) const {
			std::ofstream(path / (id + ".playerClass.xml")) << "<playerclass>" << content << "</playerclass>";
		}
	};
}

TEST_CASE("The heroes come from the game's own files") {
	const Folder folder;
	folder.Write("PC_XX_Someone", "<creatureType>3</creatureType><nameLocaleKey>Someone!0x0000000A</nameLocaleKey><localeTableID>Someone</localeTableID><creatureClass>1</creatureClass>");
	folder.Write("PC_XX_Someone_v2", "<creatureType>3</creatureType><nameLocaleKey>Someone!0x0000000b</nameLocaleKey><localeTableID>Someone</localeTableID><creatureClass>1</creatureClass>");
	folder.Write("TestCharacter", "<localeTableID>Test</localeTableID>");
	folder.Write("PC_XX_Nameless", "<creatureType>3</creatureType>");

	const auto heroes = SporeNet::ReadHeroes(folder.path);
	REQUIRE(heroes.size() == 2);
	CHECK(heroes[0].name == "Someone Alpha");
	CHECK(heroes[1].name == "Someone Gamma");
	CHECK(heroes[0].noun != heroes[1].noun);
	CHECK(heroes[1].element == 3);
	CHECK(heroes[1].heroClass == 1);
	CHECK(heroes[1].nameTextId == "0x0000000a"); // The first variant's
}

TEST_CASE("Without the game's files there are no heroes, and no crash") {
	CHECK(SporeNet::ReadHeroes("no/such/folder").empty());
}

// Saves name a hero by this name and the game by this number, so neither may ever change.
TEST_CASE("The real game has its hundred heroes" * doctest::skip(std::getenv("RECAP_GAME_DATA") == nullptr)) {
	const auto heroes = SporeNet::ReadHeroes(std::filesystem::path(std::getenv("RECAP_GAME_DATA")) / "playerclass");
	REQUIRE(heroes.size() == 100);
	std::set<uint32_t> nouns;
	for (const auto& hero : heroes) {
		nouns.insert(hero.noun);
		CHECK(hero.nameTextId.starts_with("0x"));
		CHECK(hero.element < 5);
		CHECK(hero.heroClass < 3);
	}
	CHECK(nouns.size() == 100);
	CHECK(heroes[0].name == "Andromeda Alpha");
	const auto blitz = std::ranges::find(heroes, "Blitz Alpha", &SporeNet::HeroKind::name);
	REQUIRE(blitz != heroes.end());
	CHECK(blitz->noun == 1667741389);
}
