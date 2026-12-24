#include <doctest/doctest.h>

#include "raknet/pursuitreminder.h"

using RakNet::PursuitReminder;

namespace {
	int CountRepeats(PursuitReminder& reminder, uint64_t fromMs, uint64_t toMs) {
		int count = 0;
		for (uint64_t now = fromMs; now <= toMs; now += 10) {
			count += reminder.TakeDue(now) ? 1 : 0;
		}
		return count;
	}
}

TEST_CASE("walk-first is said again past the second in which the client may not listen, and then no more") {
	PursuitReminder reminder;
	reminder.Start({ 181, 1 }, 1000);
	CHECK_FALSE(reminder.TakeDue(1050));
	CHECK(CountRepeats(reminder, 1000, 2000) == 10);
	CHECK(CountRepeats(reminder, 2010, 2200) == 2);
	CHECK(CountRepeats(reminder, 2210, 9000) == 0);
}

TEST_CASE("a repeat names the click and the hero it answers") {
	PursuitReminder reminder;
	reminder.Start({ 181, 7 }, 0);
	const auto answer = reminder.TakeDue(100);
	REQUIRE(answer);
	CHECK(answer->sequence == 181);
	CHECK(answer->objectId == 7);
}

TEST_CASE("the next order ends the repeats, and a new answer replaces the old one") {
	PursuitReminder reminder;
	reminder.Start({ 1, 1 }, 0);
	reminder.Stop();
	CHECK(CountRepeats(reminder, 0, 1000) == 0);

	reminder.Start({ 2, 1 }, 1000);
	reminder.Start({ 3, 1 }, 1050);
	CHECK_FALSE(reminder.TakeDue(1100));
	const auto answer = reminder.TakeDue(1150);
	REQUIRE(answer);
	CHECK(answer->sequence == 3);
}
