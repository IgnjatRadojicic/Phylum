// Include
#include <doctest/doctest.h>

#include "launcherorder.h"

#include <ostream>
#include <string>
#include <vector>

namespace {
	const std::string code = "0123456789abcdef0123456789abcdef";
}

TEST_CASE("The launcher sends a ticket") {
	for (const std::string end : { "", "\r" }) {
		const auto order = ParseLauncherOrder("ticket me-1@phylum.local " + code + " 300 Lunar Raptor" + end);
		REQUIRE(order);
		const auto* ticket = std::get_if<SporeNet::SignInTicket>(&*order);
		REQUIRE(ticket);
		CHECK(ticket->account == "me-1@phylum.local");
		CHECK(ticket->code == code);
		CHECK(ticket->lifetime == std::chrono::seconds(300));
		CHECK(ticket->player == "Lunar Raptor");
	}
}

TEST_CASE("The launcher says whether the player's game shows the new items") {
	for (const bool areShown : { false, true }) {
		const auto order = ParseLauncherOrder(areShown ? "items me-1@phylum.local 1" : "items me-1@phylum.local 0");
		REQUIRE(order);
		const auto* items = std::get_if<NewItemsOrder>(&*order);
		REQUIRE(items);
		CHECK(items->account == "me-1@phylum.local");
		CHECK(items->areShown == areShown);
	}
	for (const auto* wrong : { "items", "items me", "items me ", "items me 2", "items me 01", "items me 1 ", "items me x", "items ../me 1" }) {
		CHECK_FALSE(ParseLauncherOrder(wrong));
	}
}

TEST_CASE("The launcher sends the player's picture") {
	for (const uint32_t number : { 0, 4, 16 }) {
		const auto order = ParseLauncherOrder("picture me-1@phylum.local " + std::to_string(number));
		REQUIRE(order);
		const auto* picture = std::get_if<PictureOrder>(&*order);
		REQUIRE(picture);
		CHECK(picture->account == "me-1@phylum.local");
		CHECK(picture->picture == number);
	}
}

TEST_CASE("The launcher asks the server to let go of a player") {
	const auto order = ParseLauncherOrder("release me-1@friends.local " + code);
	REQUIRE(order);
	const auto* release = std::get_if<ReleaseOrder>(&*order);
	REQUIRE(release);
	CHECK(release->account == "me-1@friends.local");
	CHECK(release->answer == code);
}

TEST_CASE("The launcher mutes a player") {
	for (const uint32_t seconds : { 0u, 90u, 4'294'967'295u }) {
		const auto order = ParseLauncherOrder("mute me-1@server.local " + std::to_string(seconds));
		REQUIRE(order);
		const auto* mute = std::get_if<MuteOrder>(&*order);
		REQUIRE(mute);
		CHECK(mute->account == "me-1@server.local");
		CHECK(mute->seconds == seconds);
	}
	for (const std::string line : { "mute me-1@server.local", "mute me-1@server.local -1", "mute me-1@server.local 4294967296", "mute me-1@server.local 5 6" }) {
		CHECK_FALSE(ParseLauncherOrder(line));
	}
}

TEST_CASE("The host says something to everybody") {
	const auto order = ParseLauncherOrder("say The server restarts in 5 minutes.");
	REQUIRE(order);
	CHECK(std::get<SayOrder>(*order).text == "The server restarts in 5 minutes.");
	for (const auto& line : { std::string("say"), std::string("say "), std::string("say  x"), std::string("say a\tb"), "say " + std::string(201, 'x') }) {
		CAPTURE(line);
		CHECK_FALSE(ParseLauncherOrder(line));
	}
}

TEST_CASE("The launcher asks the server to stop") {
	const auto order = ParseLauncherOrder("stop");
	REQUIRE(order);
	CHECK(std::holds_alternative<StopOrder>(*order));
}

TEST_CASE("A line in any other form is no order") {
	for (const auto& line : std::vector<std::string> { "", "ticket", "stop now", "Stop",
		"ticket me " + code, "ticket me " + code + " 300", "ticket me " + code + " 300 ", "ticket  me " + code + " 300 Me",
		"ticket ../me " + code + " 300 Me", "ticket me " + code + "0 300 Me", "ticket me ABCDEF6789abcdef0123456789abcdef 300 Me",
		"ticket me " + code + " 0 Me", "ticket me " + code + " 601 Me", "ticket me " + code + " -5 Me",
		"ticket me " + code + " 3x Me", "ticket me " + code + " 300 M\te",
		"release me", "release me ../../x", "release ../me " + code, "picture", "picture me", "picture me ", "picture me 17", "picture me -1", "picture me 04", "picture me 4 ", "picture me x", "picture ../me 4" }) {
		CAPTURE(line);
		CHECK_FALSE(ParseLauncherOrder(line));
	}
}
