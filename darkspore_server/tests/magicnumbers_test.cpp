
// Include
#include <doctest/doctest.h>

#include "game/magicnumbers.h"

#include <pugixml.hpp>

using Game::MagicNumbers;

TEST_CASE("MagicNumbers count half of what an area attack steals") {
	const MagicNumbers numbers;
	CHECK(numbers.LeechShare(true, false) == doctest::Approx(0.5f));
	CHECK(numbers.LeechShare(true, true) == doctest::Approx(0.5f));
	CHECK(numbers.LeechShare(false, true) == doctest::Approx(1.f));
	CHECK(numbers.LeechShare(false, false) == doctest::Approx(1.f));
}

TEST_CASE("MagicNumbers read what stealing counts from the game's file") {
	pugi::xml_document document;
	document.load_string("<magicnumbers><LeechEffectivenessForAoE>0.25</LeechEffectivenessForAoE><LeechEffectivenessForBasics>2</LeechEffectivenessForBasics></magicnumbers>");
	const auto numbers = MagicNumbers::FromXml(document.child("magicnumbers"));
	CHECK(numbers.LeechShare(true, false) == doctest::Approx(0.25f));
	CHECK(numbers.LeechShare(true, true) == doctest::Approx(0.5f));
}
