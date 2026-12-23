#include <doctest/doctest.h>

#include "game/stimuli.h"

using namespace Game;

TEST_CASE("a stimulus is active until its time is over") {
	Stimuli stimuli;
	CHECK_FALSE(stimuli.IsActive(StimulusFlag::AllyDied, 100));

	stimuli.Raise(StimulusFlag::AllyDied, 100);
	CHECK(stimuli.IsActive(StimulusFlag::AllyDied, 100));
	CHECK(stimuli.IsActive(StimulusFlag::AllyDied, 99 + Stimuli::milliseconds));
	CHECK_FALSE(stimuli.IsActive(StimulusFlag::AllyDied, 100 + Stimuli::milliseconds));
}

TEST_CASE("a stimulus raised again starts over") {
	Stimuli stimuli;
	stimuli.Raise(StimulusFlag::AllyDied, 0);
	stimuli.Raise(StimulusFlag::AllyDied, 5000);
	CHECK(stimuli.IsActive(StimulusFlag::AllyDied, 4999 + Stimuli::milliseconds));
}

TEST_CASE("stimuli are told apart, and an answered one is gone") {
	Stimuli stimuli;
	stimuli.Raise(StimulusFlag::AllyDied, 0);
	CHECK_FALSE(stimuli.IsActive(StimulusFlag::AllyOfSameTypeDied, 1));

	stimuli.Raise(StimulusFlag::AllyOfSameTypeDied, 0);
	stimuli.Clear(StimulusFlag::AllyOfSameTypeDied);
	CHECK_FALSE(stimuli.IsActive(StimulusFlag::AllyOfSameTypeDied, 1));
	CHECK(stimuli.IsActive(StimulusFlag::AllyDied, 1));
}
