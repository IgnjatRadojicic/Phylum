
// Include
#include "game/gamefile.h"
#include "utils/functions.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>

using Game::GameFile;

TEST_CASE("Game files are found whatever the case of their names") {
	const auto root = std::filesystem::temp_directory_path() / "recap_game_file_test";
	std::filesystem::remove_all(root);
	std::filesystem::create_directories(root / "lua");
	std::ofstream(root / "lua" / "zelems_1.Level.xml") << "level";

	CHECK(std::filesystem::exists(GameFile::Find(root / "lua" / "zelems_1.Level.xml")));
	CHECK(std::filesystem::exists(GameFile::Find(root / "lua" / "Zelems_1.level.xml")));
	CHECK(std::filesystem::exists(GameFile::Find(root / "Lua" / "ZELEMS_1.level.XML")));
	CHECK(GameFile::Find(root / "lua" / "zelems_2.level.xml").empty());
	CHECK(GameFile::Find(root / "missing" / "zelems_1.level.xml").empty());
	CHECK(GameFile::Find({}).empty());

	std::filesystem::remove_all(root);
}

TEST_CASE("A file named after a hash has the id of the real name") {
	CHECK(GameFile::GetAssetId("0xFC016279.Noun") == utils::hash_id("ZelemSpecialHaster_Captain.Noun"));
	CHECK(GameFile::GetAssetId("ZelemBoss.Noun") == utils::hash_id("ZelemBoss.Noun"));
	CHECK(GameFile::GetAssetId("0xNotAHash.Noun") == utils::hash_id("0xNotAHash.Noun"));
}
