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
	CHECK(tickets.Use("me@phylum", code, now + 299s) == "Lunar Raptor");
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
