// Include
#include <doctest/doctest.h>

#include "sporenet/herolook.h"

using SporeNet::HeroLook;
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

TEST_CASE("A hero whose picture is missing is shown as made by EA") {
	const Folder folder;
	const HeroPictures pictures(folder.path);
	const auto missing = HeroLook::Of(4, 2, pictures, "http://here:80");
	CHECK(missing.version == HeroPictures::originalVersion);
	CHECK(missing.largePicture.empty());
	CHECK(missing.smallPicture.empty());

	CHECK(pictures.Save(4, 2, picture, picture));
	const auto found = HeroLook::Of(4, 2, pictures, "http://here:80");
	CHECK(found.version == 2);
	CHECK(found.largePicture == "http://here:80/creature_png/4_2_large.png");
	CHECK(found.smallPicture == "http://here:80/creature_png/4_2_thumb.png");
}
