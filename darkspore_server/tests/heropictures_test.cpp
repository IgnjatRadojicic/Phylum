// Include
#include <doctest/doctest.h>

#include "sporenet/heropictures.h"

using SporeNet::HeroPictures;

namespace {
	struct Folder {
		std::filesystem::path path = std::filesystem::temp_directory_path() / "recap_heropictures_test";
		Folder() { std::filesystem::remove_all(path); }
		~Folder() { std::filesystem::remove_all(path); }
	};

	constexpr std::string_view picture = "\x89PNG\r\n\x1a\nrest";
}

TEST_CASE("A hero's pictures are kept by version") {
	const Folder folder;
	const HeroPictures pictures(folder.path);
	CHECK_FALSE(pictures.Has(4, 2));
	CHECK(pictures.Save(4, 2, picture, picture));
	CHECK(pictures.Has(4, 2));
	CHECK_FALSE(pictures.Has(4, 3));
	CHECK(HeroPictures::NameOf(4, 2, "thumb") == "4_2_thumb.png");
}

TEST_CASE("What is no picture is not kept as one") {
	const Folder folder;
	const HeroPictures pictures(folder.path);
	CHECK_FALSE(pictures.Save(4, 2, picture, ""));
	CHECK_FALSE(pictures.Has(4, 2));
}

TEST_CASE("The number of a look leads to the hero's picture") {
	const HeroPictures pictures("folder");
	const auto look = HeroPictures::LookOf(4, 2, 99);
	CHECK(look != HeroPictures::LookOf(4, 3, 99));
	CHECK(HeroPictures::LookOf(4, 1, 99) == 99);

	const std::filesystem::path file = std::filesystem::path("folder") / "4_2_thumb.png";
	CHECK(pictures.Find(std::to_string(look) + "_2_thumb.png") == file);
	CHECK(pictures.Find("4_2_thumb.png") == file);
}

TEST_CASE("Heroes of two accounts with one id do not share a picture") {
	const Folder folder;
	const HeroPictures pictures(folder.path);
	CHECK(pictures.NextVersion(4, HeroPictures::originalVersion) == 2);
	CHECK(pictures.Save(4, 2, picture, picture));
	CHECK(pictures.NextVersion(4, HeroPictures::originalVersion) == 3);
	CHECK(pictures.NextVersion(5, HeroPictures::originalVersion) == 2);
}
