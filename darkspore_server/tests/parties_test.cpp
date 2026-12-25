// Include
#include <doctest/doctest.h>

#include "blaze/parties.h"

using Blaze::Parties;
using JoinResult = Parties::JoinResult;

TEST_CASE("Only who was invited joins a party") {
	Parties parties;
	const auto id = parties.Create(10, 0, "party", 100)->id;
	CHECK(parties.Create(10, 0, "again", 100)->id == id);
	CHECK(parties.Join(id, 20, 100) == JoinResult::NotInvited);
	CHECK(parties.Join(99, 20, 100) == JoinResult::NotFound);
	CHECK_FALSE(parties.Invite(20, 30, 100)); // Not in any party
	CHECK_FALSE(parties.Invite(10, 10, 100));

	CHECK(parties.Invite(10, 20, 100));
	CHECK(parties.HasInvited(10, 20, 100));
	CHECK(parties.Join(id, 30, 100) == JoinResult::NotInvited);
	CHECK(parties.Join(id, 20, 101) == JoinResult::Joined);
	CHECK(parties.Join(id, 20, 101) == JoinResult::AlreadyThere);
	CHECK(parties.GetOf(20)->id == id);
	CHECK(parties.GetOf(20)->leaderId == 10);
	CHECK(parties.Get(id)->Find(20)->place == 1);

	parties.Leave(20);
	CHECK(parties.Join(id, 20, 102) == JoinResult::NotInvited); // An invite counts once
}

TEST_CASE("An invite ends: too late, turned down, or its sender gone") {
	Parties parties;
	const auto id = parties.Create(10, 0, "party", 0)->id;
	parties.Invite(10, 20, 100);
	CHECK(parties.Join(id, 20, 100 + Parties::inviteSeconds) == JoinResult::NotInvited);

	parties.Invite(10, 20, 100);
	CHECK(parties.EndInvite(10, 20));
	CHECK_FALSE(parties.EndInvite(10, 20));
	CHECK(parties.Join(id, 20, 101) == JoinResult::NotInvited);

	parties.Invite(10, 20, 200);
	parties.Join(id, 20, 200);
	parties.Invite(10, 30, 200);
	parties.Leave(10);
	CHECK(parties.Join(id, 30, 201) == JoinResult::NotInvited);
}

TEST_CASE("The next leader is the one who has been there longest") {
	Parties parties;
	const auto id = parties.Create(10, 0, "party", 0)->id;
	for (const int64_t userId : { 20, 30, 40 }) {
		CHECK(parties.Invite(10, userId, 0));
		CHECK(parties.Join(id, userId, 0) == JoinResult::Joined);
	}
	CHECK_FALSE(parties.Invite(10, 50, 0)); // Full
	parties.Leave(10);
	CHECK(parties.Get(id)->leaderId == 20);
	CHECK(parties.Invite(20, 50, 0));
	CHECK(parties.Join(id, 50, 0) == JoinResult::Joined);
	CHECK(parties.Get(id)->Find(50)->place == 0); // The free one
	for (const int64_t userId : { 20, 30, 40, 50 }) {
		parties.Leave(userId);
	}
	CHECK_FALSE(parties.Get(id));
}

TEST_CASE("A closed party takes nobody new") {
	Parties parties;
	const auto id = parties.Create(10, 0, "party", 0)->id;
	parties.SetOpen(id, false);
	CHECK_FALSE(parties.Invite(10, 20, 0));
}

TEST_CASE("Players of one match find each other in one party") {
	Parties parties;
	const auto id = parties.Create(10, 7, "party", 0)->id;
	CHECK(parties.Create(20, 7, "party", 0)->id == id);
	CHECK(parties.Create(30, 8, "party", 0)->id != id);
	CHECK(parties.Create(40, 0, "party", 0)->id != id);
	CHECK(parties.Get(id)->members.size() == 2);
}

TEST_CASE("One who is on the way back and the others do not see each other") {
	Parties parties;
	parties.Create(10, 7, "party", 0);
	parties.Create(20, 7, "party", 0);
	const auto party = parties.Create(30, 7, "party", 0);
	parties.SetArriving(30, true);
	CHECK(party->Sees(10, 20));
	CHECK_FALSE(party->Sees(10, 30));
	CHECK_FALSE(party->Sees(30, 10));
	CHECK(party->Sees(30, 30));
	CHECK(party->SeenBy(10).members.size() == 2);
	CHECK(party->SeenBy(10).leaderId == 10);

	const auto alone = party->SeenBy(30);
	REQUIRE(alone.members.size() == 1);
	CHECK(alone.leaderId == 30);
	CHECK(alone.id == party->id);

	parties.SetArriving(30, false);
	CHECK(party->SeenBy(30).members.size() == 3);
	CHECK(party->SeenBy(30).leaderId == 10);
}

TEST_CASE("The host of a match leads its party, whoever asked for it first") {
	Parties parties;
	const auto id = parties.Create(20, 7, "party", 0)->id;
	CHECK(parties.Create(10, 7, "party", 0)->id == id);
	CHECK(parties.Get(id)->leaderId == 20);
	parties.SetLeader(10);
	CHECK(parties.Get(id)->leaderId == 10);
	parties.SetLeader(99); // In no party
	CHECK(parties.Get(id)->leaderId == 10);
}

TEST_CASE("Who stays behind hears once of those who left without a word") {
	Parties parties;
	const auto id = parties.Create(10, 0, "party", 0)->id;
	for (const auto user : { 20, 30 }) {
		REQUIRE(parties.Invite(10, user, 0));
		REQUIRE(parties.Join(id, user, 0) == Parties::JoinResult::Joined);
	}
	parties.KeepUntold(20, 10);
	parties.KeepUntold(30, 10);
	parties.Leave(10);
	CHECK(parties.TakeUntold(20) == std::vector<int64_t> { 10 });
	CHECK(parties.TakeUntold(20).empty());

	// Who leaves as well has nothing more to hear, and neither has anybody else.
	parties.Leave(30);
	CHECK(parties.TakeUntold(30).empty());
	CHECK(parties.TakeUntold(99).empty());
}

TEST_CASE("Who came back has not left") {
	Parties parties;
	const auto id = parties.Create(10, 0, "party", 0)->id;
	REQUIRE(parties.Invite(10, 20, 0));
	parties.Join(id, 20, 0);
	parties.KeepUntold(10, 20);
	parties.Leave(20);
	REQUIRE(parties.Invite(10, 20, 0));
	parties.Join(id, 20, 0);
	CHECK(parties.TakeUntold(10).empty());
}

TEST_CASE("A bot comes along without an invite, and never leads") {
	Parties parties;
	const auto id = parties.Create(10, 0, "party", 100)->id;
	REQUIRE(parties.Bring(id, 90, 100));
	CHECK_FALSE(parties.Bring(id, 90, 100)); // It is there already
	REQUIRE(parties.Invite(10, 20, 100));
	REQUIRE(parties.Join(id, 20, 100) == JoinResult::Joined);

	parties.Leave(10);
	CHECK(parties.Get(id)->leaderId == 20);

	parties.Leave(20);
	CHECK(parties.Get(id) == nullptr);
	CHECK(parties.GetOf(90) == nullptr); // Free for the next one who asks
}
