// Include
#include <doctest/doctest.h>

#include "sporenet/signintickets.h"

#include <ostream>

using namespace std::chrono_literals;
using SporeNet::SignInTickets;

namespace {
	const std::string code(32, 'a');
	const std::string otherCode(32, 'b');
	const SignInTickets::Time now {};
}

TEST_CASE("A ticket signs its account in once") {
	SignInTickets tickets;
	tickets.Add({ "me@phylum", code, 300s, "Lunar Raptor" }, now);
	const auto ticket = tickets.Use("me@phylum", code, now + 299s);
	REQUIRE(ticket);
	CHECK(ticket->player == "Lunar Raptor");
	CHECK_FALSE(ticket->picture);
	CHECK_FALSE(tickets.Use("me@phylum", code, now + 299s));
}

TEST_CASE("A ticket is for its own account and time") {
	SignInTickets tickets;
	tickets.Add({ "me@phylum", code, 300s, "Me" }, now);
	CHECK_FALSE(tickets.Use("you@phylum", code, now));
	CHECK_FALSE(tickets.Use("me@phylum", "", now));
	CHECK_FALSE(tickets.Use("me@phylum", otherCode, now));
	CHECK(tickets.Use("me@phylum", code, now)); // The wrong tries did not use it up

	tickets.Add({ "me@phylum", code, 300s, "Me" }, now);
	CHECK_FALSE(tickets.Use("me@phylum", code, now + 300s));
}

TEST_CASE("A new ticket replaces the account's old one") {
	SignInTickets tickets;
	tickets.Add({ "me@phylum", code, 300s, "Me" }, now);
	tickets.Add({ "me@phylum", otherCode, 300s, "Me" }, now);
	CHECK_FALSE(tickets.Use("me@phylum", code, now));
	CHECK(tickets.Use("me@phylum", otherCode, now));
}

TEST_CASE("Whether a game shows the new items goes with the tickets of its account, until told otherwise") {
	SignInTickets tickets;
	const auto shows = [&tickets](const std::string& account) {
		tickets.Add({ account, code, 300s, "Me" }, now);
		return tickets.Use(account, code, now)->showsNewItems;
	};
	CHECK_FALSE(shows("me@phylum"));
	tickets.SetShowsNewItems("me@phylum", true);
	CHECK(shows("me@phylum"));
	CHECK(shows("me@phylum")); // After a lost connection
	CHECK_FALSE(shows("you@phylum"));
	tickets.SetShowsNewItems("me@phylum", false);
	CHECK_FALSE(shows("me@phylum"));
}

TEST_CASE("A picture goes with the tickets of its account") {
	SignInTickets tickets;
	tickets.SetPicture("me@phylum", 4);
	tickets.Add({ "me@phylum", code, 300s, "Me" }, now);
	tickets.Add({ "you@phylum", code, 300s, "You" }, now);
	CHECK(tickets.Use("me@phylum", code, now)->picture == 4u);
	CHECK_FALSE(tickets.Use("you@phylum", code, now)->picture);

	tickets.Add({ "me@phylum", code, 300s, "Me" }, now); // After a lost connection
	CHECK(tickets.Use("me@phylum", code, now)->picture == 4u);
}
