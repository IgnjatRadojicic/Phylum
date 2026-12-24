// Include
#include <doctest/doctest.h>

#include "scheduler.h"

#include <atomic>
#include <chrono>

TEST_CASE("Tasks run once their time has come, unless cancelled") {
	std::atomic<int> ran = 0;
	Scheduler scheduler;
	const auto cancelled = scheduler.AddTask(30, [&](uint32_t) { ran += 100; });
	scheduler.AddTask(5, [&](uint32_t) { ++ran; });
	scheduler.CancelTask(cancelled);
	std::this_thread::sleep_for(std::chrono::milliseconds(120));
	scheduler.Shutdown();
	CHECK(ran == 1);
}

TEST_CASE("A scheduler always closes, however soon") {
	for (int i = 0; i < 300; ++i) {
		Scheduler scheduler;
		if (i % 2 == 0) {
			scheduler.AddTask(0, [](uint32_t) {});
		}
		scheduler.Shutdown();
	}
	CHECK(true);
}
