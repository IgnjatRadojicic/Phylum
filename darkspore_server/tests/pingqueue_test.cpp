#include <doctest/doctest.h>

#include "raknet/pingqueue.h"

using RakNet::PingQueue;
using Question = RakNet::PingQueue::Question;

TEST_CASE("Answers belong to the questions in the order they were asked") {
	PingQueue pings;
	pings.Ask(Question::LevelLoaded);
	pings.Ask(Question::CreaturesRead);
	CHECK(pings.IsWaitingFor(Question::CreaturesRead));
	CHECK(pings.TakeAnswer() == Question::LevelLoaded);
	CHECK(pings.IsWaitingFor(Question::CreaturesRead));
	CHECK(pings.TakeAnswer() == Question::CreaturesRead);
	CHECK_FALSE(pings.IsWaitingFor(Question::CreaturesRead));
}

TEST_CASE("An answer nobody asked for starts nothing") {
	PingQueue pings;
	CHECK(pings.TakeAnswer() == Question::None);
}

TEST_CASE("A new level forgets what the last one left open") {
	PingQueue pings;
	pings.Ask(Question::CreaturesRead);
	pings.Ask(Question::LevelLoaded);
	CHECK_FALSE(pings.IsWaitingFor(Question::CreaturesRead));
	CHECK(pings.TakeAnswer() == Question::LevelLoaded);
}
