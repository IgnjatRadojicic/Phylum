#include <doctest/doctest.h>

#include "game/threatlist.h"

using namespace Game;

TEST_CASE("the most hated target comes first, and of equals the one noticed first") {
	ThreatList list;
	list.Add(1, ThreatList::noticed, 0, 0);
	list.Add(2, ThreatList::noticed, 0, 0);
	CHECK(list.Ordered() == std::vector<uint32_t> { 1, 2 });

	list.Add(2, 10, 0, 0);
	CHECK(list.Ordered() == std::vector<uint32_t> { 2, 1 });
	CHECK(list.Get(2) == doctest::Approx(15));
}

TEST_CASE("the target's attributes raise and lower the threat it makes") {
	ThreatList list;
	list.Add(1, 10, 0.5f, 0);
	list.Add(2, 10, 0, 0.25f);
	CHECK(list.Get(1) == doctest::Approx(15));
	CHECK(list.Get(2) == doctest::Approx(7.5));
}

TEST_CASE("even a harmless hit puts its attacker on the list") {
	ThreatList list;
	CHECK(list.IsEmpty());
	list.Add(1, 0, 0, 0);
	CHECK(list.Contains(1));
	CHECK(list.Get(1) > 0);
}

TEST_CASE("a swapped-in hero inherits the threat of the one it replaces") {
	ThreatList list;
	list.Add(1, 10, 0, 0);
	list.Add(2, 5, 0, 0);
	list.Replace(1, 3);
	CHECK(list.Ordered() == std::vector<uint32_t> { 3, 2 });

	list.Replace(3, 2);
	CHECK(list.Ordered() == std::vector<uint32_t> { 2 });
	CHECK(list.Get(2) == doctest::Approx(15));
	list.Replace(9, 4);
	CHECK_FALSE(list.Contains(4));
}

TEST_CASE("targets that are gone leave the list") {
	ThreatList list;
	list.Add(1, 5, 0, 0);
	list.Add(2, 5, 0, 0);
	list.RemoveIf([](uint32_t target) { return target == 1; });
	CHECK(list.Ordered() == std::vector<uint32_t> { 2 });
	CHECK(list.Get(1) == 0);
}

TEST_CASE("the end of a taunt takes away what it gave, and what the hero did stays") {
	ThreatList list;
	list.Add(1, 30, 0, 0);
	list.Add(2, 10, 0, 0);
	list.Add(2, 10000000, 0, 0);
	CHECK(list.Ordered() == std::vector<uint32_t> { 2, 1 });
	list.Add(2, 5, 0, 0);
	list.Add(2, -10000000, 0, 0);
	CHECK(list.Get(2) == doctest::Approx(15));
	CHECK(list.Ordered() == std::vector<uint32_t> { 1, 2 });
}

TEST_CASE("less threat than none leaves the target on the list, and puts nobody on it") {
	ThreatList list;
	list.Add(1, 5, 0, 0);
	list.Add(1, -100, 0, 0);
	CHECK(list.Contains(1));
	CHECK(list.Get(1) > 0);
	list.Add(2, -100, 0, 0);
	CHECK_FALSE(list.Contains(2));
}

TEST_CASE("a taunt ends as well when the hero who taunted was swapped out") {
	ThreatList list;
	list.Add(1, 10, 0, 0);
	list.Add(1, 10000000, 0, 0);
	list.Replace(1, 2);
	list.Replace(2, 3);
	list.Add(1, -10000000, 0, 0);
	CHECK(list.Get(3) == doctest::Approx(10));

	// And back again, without going round in circles
	list.Replace(3, 1);
	list.Add(3, -4, 0, 0);
	CHECK(list.Get(1) == doctest::Approx(6));
}
