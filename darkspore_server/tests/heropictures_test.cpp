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

TEST_CASE("A hero's pictures are kept by the version that comes from them") {
	const Folder folder;
	const HeroPictures pictures(folder.path);
	// Worked out elsewhere: the launcher and other computers have to get the same.
	constexpr uint32_t version = 1007329475;
	CHECK_FALSE(pictures.Has(4, version));
	CHECK(pictures.Save(4, picture, picture) == version);
	CHECK(pictures.Has(4, version));
	CHECK_FALSE(pictures.Has(4, version + 1));
	CHECK(HeroPictures::NameOf(4, 2, "thumb") == "4_2_thumb.png");
}

TEST_CASE("What is no picture is not kept as one") {
	const Folder folder;
	const HeroPictures pictures(folder.path);
	CHECK_FALSE(pictures.Save(4, picture, ""));
	CHECK_FALSE(pictures.Has(4, HeroPictures::VersionOf(picture)));
}

TEST_CASE("A picture larger than any of the game's is not kept") {
	const Folder folder;
	const HeroPictures pictures(folder.path);
	const std::string most = std::string(picture) + std::string(HeroPictures::largest - picture.size(), 'x');
	CHECK(pictures.Save(4, most, picture));
	CHECK_FALSE(pictures.Save(4, most + "x", picture));
	CHECK_FALSE(pictures.Save(4, picture, most + "x"));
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

TEST_CASE("Two looks of heroes with one id do not share a version") {
	const std::string other = std::string(picture) + "!";
	CHECK(HeroPictures::VersionOf(picture) != HeroPictures::VersionOf(other));
	// The number of a look has the hero's id below the version, and a level's messages take it as a signed one.
	CHECK(HeroPictures::VersionOf(other) > HeroPictures::originalVersion);
	CHECK(HeroPictures::VersionOf(other) < 1u << 30);
}

TEST_CASE("A hero whose picture is missing is shown as made by EA") {
	const Folder folder;
	const HeroPictures pictures(folder.path);
	const auto missing = HeroLook::Of(4, 2, pictures, "http://here:80");
	CHECK(missing.version == HeroPictures::originalVersion);
	CHECK(missing.largePicture.empty());
	CHECK(missing.smallPicture.empty());

	const auto version = pictures.Save(4, picture, picture).value_or(0);
	const auto found = HeroLook::Of(4, version, pictures, "http://here:80");
	CHECK(found.version == version);
	CHECK(found.largePicture == "http://here:80/creature_png/" + HeroPictures::NameOf(4, version, "large"));
	CHECK(found.smallPicture == "http://here:80/creature_png/" + HeroPictures::NameOf(4, version, "thumb"));
}
