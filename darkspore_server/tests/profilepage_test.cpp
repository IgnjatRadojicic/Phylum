// Include
#include <doctest/doctest.h>

#include "sporenet/profilepage.h"

#include <ostream>
#include <string>

using SporeNet::ProfileHero;
using SporeNet::ProfilePage;

namespace {
	const ProfileHero blitz {
		.id = 7, .nameKey = "0xdf75b8ce!0x0ababafd", .type = "plasma", .heroClass = "ravager",
		.gearScore = 31.6f, .itemPoints = 300, .largePicture = "large.png", .smallPicture = "small.png"
	};
}

TEST_CASE("a hero's text lies in the table named after it, whatever its variant") {
	CHECK(ProfilePage::TextKey("Blitz Alpha", "0x0ababafd") == "0xdf75b8ce!0x0ababafd");
	CHECK(ProfilePage::TextKey("Blitz Delta", "0x0b6527ad") == "0xdf75b8ce!0x0b6527ad");
	CHECK(ProfilePage::TextKey("Wraith Beta", "0x0b6527ab") == "0x06458f60!0x0b6527ab");
	CHECK(ProfilePage::TextKey("SRS-42 Alpha", "0x0abae8cc") == "0x5bf69228!0x0abae8cc");
}

TEST_CASE("every hero has all that the page reads, and nothing empty") {
	pugi::xml_document answer;
	auto response = answer.append_child("response");
	ProfilePage::WriteHeroes(response, { blitz });
	ProfilePage::WriteSquad(response, "Squad 1", { blitz });

	const auto deck = response.child("decks").child("deck");
	CHECK(deck.child("name").text().get() == std::string("Squad 1"));
	for (const auto& hero : { response.child("creatures").child("creature"), deck.child("creatures").child("creature") }) {
		for (const auto name : { "id", "name_locale_id", "type_a", "class", "gear_score", "item_points", "png_large_url", "png_thumb_url" }) {
			CAPTURE(name);
			CHECK(hero.child(name).text().get() != std::string());
		}
		CHECK(hero.child("gear_score").text().get() == std::string("32"));
	}
}

TEST_CASE("a player without heroes still has the lists") {
	pugi::xml_document answer;
	auto response = answer.append_child("response");
	ProfilePage::WriteHeroes(response, {});
	ProfilePage::WriteSquad(response, "Squad 1", {});
	CHECK(response.child("creatures"));
	CHECK(response.child("decks").child("deck").child("creatures"));
}

TEST_CASE("the page of one hero finds all it reads, even of a hero with nothing on it") {
	SporeNet::HeroDetails details { .hero = blitz, .descriptionKey = "0xdf75b8ce!0x0acaf252", .owner = 5, .stats = "STR,0,0;",
		.abilityValues = "0!0,0;", .abilityShown = "0!0!0;", .slots = "all" };
	details.items.push_back({ .slot = "weapon", .level = 3, .classTypes = "all", .scienceTypes = "bio,plasma", .rarity = 9 });
	pugi::xml_document answer;
	auto response = answer.append_child("response");
	ProfilePage::WriteDetails(response, details);

	for (const auto name : { "name_locale_id", "text_locale_id", "name", "type_a", "creator_id", "weapon_min_damage", "weapon_max_damage",
		"class", "stats_template_ability", "stats", "stats_template", "stats_template_ability_keyvalues", "stats_ability_keyvalues",
		"creature_parts", "ability_passive", "ability_basic", "ability_random", "ability_special_1", "ability_special_2", "png_large_url", "png_thumb_url" }) {
		CAPTURE(name);
		CHECK(response.child(name).text().get() != std::string());
	}
	size_t abilities = 0;
	for (const auto& ability : response.children("ability")) {
		++abilities;
		CHECK(ability.child("locale_name").text().get() != std::string());
		CHECK(ability.child("locale_description").text().get() != std::string());
	}
	CHECK(abilities == 5);

	const auto part = response.child("parts").child("part");
	for (const auto name : { "type_full", "is_flair", "stats", "cost", "level", "class_types_full", "science_types_full", "rarity_full",
		"rigblock_asset_id", "png_key", "suffix_asset_id", "prefix_asset_id", "prefix_secondary_asset_id", "rarity", "weapon_damage_modifier" }) {
		CAPTURE(name);
		CHECK(part.child(name).text().get() != std::string());
	}
	CHECK(part.child("rarity_full").text().get() == std::string("epicunique")); // The last there is
}
