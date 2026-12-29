
// Include
#include <doctest/doctest.h>

#include "game/gambitorder.h"

using Game::GambitOrder;
using Verdict = GambitOrder::Verdict;

TEST_CASE("GambitOrder casts the first gambit that reaches") {
	GambitOrder order;
	CHECK((order.Judge(true, false, 30.f) == Verdict::Cast));
}

TEST_CASE("GambitOrder has an attack that reaches go before walking up for an earlier one") {
	GambitOrder order;
	CHECK((order.Judge(false, true, 30.f) == Verdict::WalkUp));
	CHECK((order.Judge(true, false, 30.f) == Verdict::Cast));
}

TEST_CASE("GambitOrder walks up for the first gambit when nothing reaches") {
	GambitOrder order;
	CHECK((order.Judge(false, false, 30.f) == Verdict::WalkUp));
	CHECK((order.Judge(false, true, 30.f) == Verdict::Skip));
}

TEST_CASE("GambitOrder keeps a pose from standing in for the walk") {
	GambitOrder order;
	CHECK((order.Judge(false, true, 30.f) == Verdict::WalkUp));
	CHECK((order.Judge(true, true, 30.f) == Verdict::Skip));
}

TEST_CASE("GambitOrder keeps an ability without a range from going before the walk") {
	GambitOrder order;
	CHECK((order.Judge(false, false, 20.f) == Verdict::WalkUp));
	CHECK((order.Judge(true, false, 0.f) == Verdict::Skip));

	GambitOrder close;
	CHECK((close.Judge(true, false, 0.f) == Verdict::Cast));
}
