// Include
#include <doctest/doctest.h>

#include "game/botbrain.h"

using Game::BotBrain;
using Kind = BotBrain::Order::Kind;
using Use = BotBrain::Button::Use;

namespace {
	BotBrain::View Fight(float distance) {
		BotBrain::View view;
		view.now = 1000;
		view.self = { .id = 1, .position = { 0, 0, 0 }, .radius = 1, .health = 1 };
		view.foes = { { .id = 9, .position = { distance, 0, 0 }, .radius = 1, .health = 1 } };
		view.squad = { { { true, 1.f }, { true, 0.6f }, { true, 0.9f } } };
		view.buttons = { { .index = 0, .range = 3, .isReady = true } };
		return view;
	}
}

TEST_CASE("A bot walks up to its foe and then attacks") {
	const auto walk = BotBrain(BotBrain::Skill::Normal).Decide(Fight(20.f));
	CHECK(walk.kind == Kind::Walk);
	CHECK(walk.place.x > 14.f);
	CHECK(walk.place.x < 18.f);
	const auto attack = BotBrain(BotBrain::Skill::Normal).Decide(Fight(4.f));
	CHECK(attack.kind == Kind::Press);
	CHECK(attack.index == 0);
	CHECK(attack.target == 9);
}

TEST_CASE("A better bot looks more often") {
	BotBrain easy(BotBrain::Skill::Easy), hard(BotBrain::Skill::Hard);
	auto view = Fight(4.f);
	easy.Decide(view);
	hard.Decide(view);
	view.now += 300;
	CHECK(easy.Decide(view).kind == Kind::Nothing);
	CHECK(hard.Decide(view).kind == Kind::Press);
}

TEST_CASE("A fallen hero is followed by the healthiest that can come") {
	auto view = Fight(4.f);
	view.self.health = 0;
	view.canSwap = false;
	const auto order = BotBrain(BotBrain::Skill::Easy).Decide(view);
	CHECK(order.kind == Kind::Swap);
	CHECK(order.index == 2);
	view.squad[1].canCome = view.squad[2].canCome = false;
	CHECK(BotBrain(BotBrain::Skill::Easy).Decide(view).kind == Kind::Nothing);
}

TEST_CASE("A badly hurt hero is taken out, but not by an easy bot, nor for one who is no better") {
	auto view = Fight(4.f);
	view.self.health = 0.12f;
	CHECK(BotBrain(BotBrain::Skill::Hard).Decide(view).kind == Kind::Swap);
	CHECK(BotBrain(BotBrain::Skill::Easy).Decide(view).kind == Kind::Press);
	view.squad[1].health = view.squad[2].health = 0.2f;
	CHECK(BotBrain(BotBrain::Skill::Normal).Decide(view).kind == Kind::Press);
}

TEST_CASE("With nobody to swap to, a badly hurt bot runs, and not again at once") {
	auto view = Fight(4.f);
	view.self.health = 0.05f;
	view.canSwap = false;
	BotBrain bot(BotBrain::Skill::Normal);
	const auto order = bot.Decide(view);
	CHECK(order.kind == Kind::Walk);
	CHECK(order.place.x < -6.f);
	view.now += 1000;
	CHECK(bot.Decide(view).kind == Kind::Press);
}

TEST_CASE("Who cannot act gives no orders") {
	auto view = Fight(4.f);
	view.canAct = false;
	CHECK(BotBrain(BotBrain::Skill::Hard).Decide(view).kind == Kind::Nothing);
}

TEST_CASE("Healing goes to whoever needs it and is in reach") {
	auto view = Fight(4.f);
	view.friends = { { .id = 2, .position = { 0, 30, 0 }, .radius = 1, .health = 0.1f }, { .id = 3, .position = { 0, 8, 0 }, .radius = 1, .health = 0.2f } };
	view.buttons.push_back({ .index = 2, .use = Use::Heal, .range = 12, .isReady = true });
	const auto friendly = BotBrain(BotBrain::Skill::Normal).Decide(view);
	CHECK(friendly.index == 2);
	CHECK(friendly.target == 3);
	view.self.health = 0.3f;
	CHECK(BotBrain(BotBrain::Skill::Normal).Decide(view).target == 1);
}

TEST_CASE("Abilities take turns, with a pause between them") {
	auto view = Fight(4.f);
	view.buttons.push_back({ .index = 1, .range = 10, .isReady = true });
	view.buttons.push_back({ .index = 2, .range = 10, .isReady = true });
	view.buttons.push_back({ .index = 3, .range = 1, .isReady = true }); // Does not reach
	BotBrain bot(BotBrain::Skill::Hard);
	CHECK(bot.Decide(view).index == 1);
	view.now += 300;
	CHECK(bot.Decide(view).index == 0);
	view.now += 3000;
	CHECK(bot.Decide(view).index == 2);
	view.now += 3000;
	CHECK(bot.Decide(view).index == 1);
}

TEST_CASE("A foe who is nearly down comes first, except for an easy bot") {
	auto view = Fight(3.f);
	view.foes.push_back({ .id = 10, .position = { 0, 4, 0 }, .radius = 1, .health = 0.1f });
	CHECK(BotBrain(BotBrain::Skill::Normal).Decide(view).target == 10);
	CHECK(BotBrain(BotBrain::Skill::Easy).Decide(view).target == 9);
}

TEST_CASE("A good bot with a ranged hero steps back from a foe who is close") {
	auto view = Fight(4.f);
	view.buttons[0].range = 15;
	const auto order = BotBrain(BotBrain::Skill::Hard).Decide(view);
	CHECK(order.kind == Kind::Walk);
	CHECK(order.place.x < 0.f);
	CHECK(BotBrain(BotBrain::Skill::Normal).Decide(view).kind == Kind::Press);
}

TEST_CASE("Without a foe a bot stays near its leader") {
	auto view = Fight(4.f);
	view.foes.clear();
	CHECK(BotBrain(BotBrain::Skill::Normal).Decide(view).kind == Kind::Nothing);
	view.leader = { .id = 2, .position = { 20, 0, 0 }, .radius = 1, .health = 1 };
	const auto order = BotBrain(BotBrain::Skill::Normal).Decide(view);
	CHECK(order.kind == Kind::Walk);
	CHECK(order.place.x > 10.f);
	view.leader->position.x = 7.f;
	CHECK(BotBrain(BotBrain::Skill::Normal).Decide(view).kind == Kind::Nothing);
}

TEST_CASE("A foe far from its leader is left alone") {
	auto view = Fight(10.f);
	view.leader = { .id = 2, .position = { -20, 0, 0 }, .radius = 1, .health = 1 };
	const auto order = BotBrain(BotBrain::Skill::Hard).Decide(view);
	CHECK(order.kind == Kind::Walk);
	CHECK(order.place.x < 0); // After the leader instead
}
