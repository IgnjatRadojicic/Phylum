
#include <doctest/doctest.h>

#include "game/difficultytuning.h"

#include <pugixml.hpp>

using namespace Game;

TEST_CASE("difficulty tuning is read from the game's nested entries") {
	pugi::xml_document document;
	REQUIRE(document.load_string(R"(
		<difficultytuning>
			<HealthPercentIncrease>
				<entry><entry>0.60000</entry></entry>
				<entry><entry>0.72000</entry></entry>
			</HealthPercentIncrease>
			<DamagePercentIncrease>
				<entry><entry>1.00000</entry></entry>
				<entry><entry>1.05000</entry></entry>
			</DamagePercentIncrease>
			<RatingConversion>
				<entry><entry>10.00000</entry></entry>
				<entry><entry>10.53000</entry></entry>
				<entry><entry>11.11000</entry></entry>
			</RatingConversion>
			<StarModeHealthMult>1.20000</StarModeHealthMult>
			<StarModeDamageMult>1.05000</StarModeDamageMult>
			<StarModeEliteChanceAdd>0.05000</StarModeEliteChanceAdd>
		</difficultytuning>)"));

	const auto tuning = DifficultyTuning::FromXml(document.child("difficultytuning"));
	CHECK(tuning.GetRatingConversion(1) == doctest::Approx(10.f));
	CHECK(tuning.GetRatingConversion(2) == doctest::Approx(10.53f));
	CHECK(tuning.GetRatingConversion(3) == doctest::Approx(11.11f));
	CHECK(tuning.GetHealthMultiplier(1) == doctest::Approx(0.6f));
	CHECK(tuning.GetHealthMultiplier(2) == doctest::Approx(0.72f));
	CHECK(tuning.GetDamageMultiplier(2) == doctest::Approx(1.05f));
	CHECK(tuning.GetHealthMultiplier(2, 2) == doctest::Approx(0.72f * 1.44f));
	CHECK(tuning.GetDamageMultiplier(1, 5) == doctest::Approx(1.27628f));
	CHECK(tuning.GetExtraEliteChance(0) == 0.f);
	CHECK(tuning.GetExtraEliteChance(3) == doctest::Approx(0.15f));
}

TEST_CASE("rating conversion outside the table gives the nearest end") {
	const DifficultyTuning tuning({ .ratingConversion = { 10.f, 20.f, 30.f }, .health = {}, .damage = {} });
	CHECK(tuning.GetRatingConversion(0) == 10.f);
	CHECK(tuning.GetRatingConversion(99) == 30.f);
}

TEST_CASE("without tables enemies are left as they are") {
	const DifficultyTuning tuning;
	CHECK(tuning.GetRatingConversion(1) == 0.f);
	CHECK(tuning.GetHealthMultiplier(1) == 1.f);
	CHECK(tuning.GetDamageMultiplier(1) == 1.f);
	CHECK(tuning.GetHealthMultiplier(1, 9) == 1.f);
}
