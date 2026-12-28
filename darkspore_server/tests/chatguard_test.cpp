// Include
#include <doctest/doctest.h>

#include "blaze/chatguard.h"

#include <ostream> // MSVC needs it to print what a CHECK compares

using Blaze::ChatGuard;
using Blaze::ChatRules;
using Verdict = ChatGuard::Verdict;

namespace {
	constexpr uint64_t start = 100'000'000;

	ChatRules Strict() {
		ChatRules rules;
		rules.messages = { .atOnce = 3, .oneEveryMs = 2000 };
		rules.invites = { .atOnce = 2, .oneEveryMs = 10'000 };
		rules.longest = 20;
		rules.sameAgainMs = 30'000;
		rules.muteAfter = 3;
		rules.muteMs = 5 * 60'000;
		rules.blockedWords = ChatRules::ReadWords(" Darn, bad word ,,");
		return rules;
	}
}

TEST_CASE("At home everybody may write as they like") {
	ChatGuard guard;
	for (int i = 0; i < 100; ++i) {
		CHECK((guard.Check("ana", "the same", true, start) == Verdict::Fine));
		CHECK(guard.MayInvite("ana", start));
	}
}

TEST_CASE("Some messages at once are fine, then one after the other") {
	ChatGuard guard(Strict());
	CHECK((guard.Check("ana", "1", true, start) == Verdict::Fine));
	CHECK((guard.Check("ana", "2", true, start) == Verdict::Fine));
	CHECK((guard.Check("ana", "3", true, start) == Verdict::Fine));
	CHECK((guard.Check("ana", "4", true, start) == Verdict::TooFast));
	CHECK((guard.Check("bo", "1", true, start) == Verdict::Fine)); // Others are not held up by that
	CHECK((guard.Check("ana", "5", true, start + 2000) == Verdict::Fine));
	CHECK((guard.Check("ana", "6", true, start + 2000) == Verdict::TooFast));
	CHECK((guard.Check("ana", "7", true, start + 20'000) == Verdict::Fine));
}

TEST_CASE("Who does not stop is muted for a while") {
	ChatGuard guard(Strict());
	for (const auto* text : { "1", "2", "3" }) {
		(void)guard.Check("ana", text, true, start);
	}
	CHECK((guard.Check("ana", "4", true, start) == Verdict::TooFast));
	CHECK((guard.Check("ana", "5", true, start) == Verdict::TooFast));
	CHECK((guard.Check("ana", "6", true, start) == Verdict::Muted));
	CHECK(guard.Explain("ana", Verdict::Muted, start) == "(Server) You are muted for 5 more minutes.");
	CHECK(guard.Explain("ana", Verdict::Muted, start + 1000).empty()); // Told a moment ago
	CHECK((guard.Check("ana", "7", false, start + 4 * 60'000) == Verdict::Muted));
	CHECK((guard.Check("ana", "8", true, start + 5 * 60'000 + 1) == Verdict::Fine));
}

TEST_CASE("Long messages, the same again, and blocked words do not go out") {
	ChatGuard guard(Strict());
	CHECK((guard.Check("ana", "this one is a little too long", true, start) == Verdict::TooLong));
	CHECK((guard.Check("ana", "hello", true, start) == Verdict::Fine));
	CHECK((guard.Check("ana", "hello", true, start + 10'000) == Verdict::Repeated));
	CHECK((guard.Check("ana", "hello", true, start + 60'000) == Verdict::Fine));
	CHECK((guard.Check("bo", "DARN it", true, start) == Verdict::Blocked));
	CHECK((guard.Check("cy", "a bad word!", true, start) == Verdict::Blocked));
	CHECK((guard.Check("cy", "darning socks", true, start) == Verdict::Fine)); // Only whole words
}

TEST_CASE("A host can close the lobby's chat, and an admin can mute") {
	auto rules = Strict();
	rules.hasLobby = false;
	ChatGuard guard(rules);
	CHECK((guard.Check("ana", "hello", true, start) == Verdict::NoLobby));
	CHECK((guard.Check("ana", "hello", false, start) == Verdict::Fine)); // The party's is another one

	guard.Mute("ana", start + 90'000);
	CHECK((guard.Check("ana", "why", false, start + 10'000) == Verdict::Muted));
	CHECK(guard.Explain("ana", Verdict::Muted, start + 60'000) == "(Server) You are muted for 1 more minute.");
	guard.Mute("ana", 0);
	CHECK((guard.Check("ana", "thanks", false, start + 10'000) == Verdict::Fine));
}

TEST_CASE("Invites have a limit of their own") {
	ChatGuard guard(Strict());
	CHECK(guard.MayInvite("ana", start));
	CHECK(guard.MayInvite("ana", start));
	CHECK_FALSE(guard.MayInvite("ana", start));
	CHECK((guard.Check("ana", "come", true, start) == Verdict::Fine));
	CHECK(guard.MayInvite("ana", start + 10'000));
}

TEST_CASE("A mute outlasts the tidying up") {
	ChatGuard guard(Strict());
	constexpr uint64_t hour = 3'600'000;
	guard.Mute("ana", start + 48 * hour);
	CHECK((guard.Check("bo", "1", true, start + 24 * hour) == Verdict::Fine));
	CHECK((guard.Check("ana", "1", true, start + 24 * hour) == Verdict::Muted));
}
