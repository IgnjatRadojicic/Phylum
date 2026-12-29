
#include <doctest/doctest.h>

#include "utils/log.h"

TEST_CASE("Nobody writes lines of their own into the log, or fills it") {
	CHECK(utils::OneLine("Silver Gecko") == "Silver Gecko");
	CHECK(utils::OneLine("Ana\nNOTICE Ben\x1b[31m\r\x7f") == "Ana?NOTICE Ben?[31m??");
	CHECK(utils::OneLine("Žana") == "Žana");
	CHECK(utils::OneLine(std::string(60000, 'x'), 60) == std::string(60, 'x') + "... (60000 characters)");
	CHECK(utils::OneLine("").empty());
}
