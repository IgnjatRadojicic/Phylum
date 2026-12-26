#include <doctest/doctest.h>

#include <ostream>

#include "game/devcommandline.h"

using Game::DevCommandLine;

TEST_CASE("a command is its first word, in any case") {
	CHECK(DevCommandLine("  God on ").GetName() == "god");
	CHECK(DevCommandLine("").GetName().empty());
}

TEST_CASE("a switch follows the word, or flips without one") {
	CHECK(DevCommandLine("god on").GetSwitch(true));
	CHECK_FALSE(DevCommandLine("god off").GetSwitch(false));
	CHECK(DevCommandLine("god").GetSwitch(false));
	CHECK_FALSE(DevCommandLine("god").GetSwitch(true));
}

TEST_CASE("a place needs three whole numbers") {
	const auto place = DevCommandLine("tp -10.5 20 0").GetPosition();
	REQUIRE(place);
	CHECK(place->x == doctest::Approx(-10.5));
	CHECK(place->y == doctest::Approx(20));
	CHECK_FALSE(DevCommandLine("tp 10 20").GetPosition());
	CHECK_FALSE(DevCommandLine("tp 10 20 0x").GetPosition());
	CHECK_FALSE(DevCommandLine("tp nan 20 0").GetPosition());
}

TEST_CASE("arguments that are not there are empty") {
	const DevCommandLine line("tp Teleporter 2");
	CHECK(line.GetArgument(0) == "Teleporter");
	CHECK(line.GetNumber(1) == 2.f);
	CHECK_FALSE(line.GetNumber(0));
	CHECK(line.GetArgument(5).empty());
}

TEST_CASE("a command can say whose hero it is for") {
	const DevCommandLine line("As friend TP 1 2 3");
	CHECK(line.GetPlayer() == "friend");
	CHECK(line.GetName() == "tp");
	CHECK(line.GetPosition());
	CHECK(DevCommandLine("where").GetPlayer().empty());
	CHECK(DevCommandLine("as friend").GetName().empty());
}

TEST_CASE("a friend who came through the launcher gives no commands") {
	CHECK(Game::MayGiveDevCommands("127.0.0.1"));
	CHECK(Game::MayGiveDevCommands("192.168.0.7")); // Another computer of a tester; the match still has to be theirs
	CHECK_FALSE(Game::MayGiveDevCommands("127.0.0.2"));
	CHECK_FALSE(Game::MayGiveDevCommands("127.0.0.4"));
	CHECK_FALSE(Game::MayGiveDevCommands("")); // Already gone, so nobody knows who it was
}
