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
