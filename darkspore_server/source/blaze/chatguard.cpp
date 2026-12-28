
// Include
#include "chatguard.h"

#include <algorithm>
#include <ranges>

// Blaze
namespace Blaze {
	namespace {
		constexpr uint64_t minute = 60'000;

		char ToLower(char c) {
			return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
		}

		std::string ToLower(std::string_view text) {
			std::string lower(text);
			std::ranges::transform(lower, lower.begin(), [](char c) { return ToLower(c); });
			return lower;
		}

		// Letters outside of ASCII count as well: they are part of a word.
		bool IsInWord(char c) {
			return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || static_cast<unsigned char>(c) >= 0x80;
		}

		std::string_view Trim(std::string_view text) {
			const auto start = text.find_first_not_of(' ');
			return start == std::string_view::npos ? std::string_view() : text.substr(start, text.find_last_not_of(' ') - start + 1);
		}
	}

	// ChatRules
	std::vector<std::string> ChatRules::ReadWords(std::string_view text) {
		std::vector<std::string> words;
		for (const auto part : std::views::split(text, ',')) {
			if (const auto word = Trim(std::string_view(part.begin(), part.end())); !word.empty()) {
				words.push_back(ToLower(word));
			}
		}
		return words;
	}

	// ChatGuard
	ChatGuard::Verdict ChatGuard::Check(const std::string& account, std::string_view text, bool isLobby, uint64_t now) {
		ForgetQuietOnes(now);
		auto& player = mPlayers[account];
		const auto verdict = Judge(player, text, isLobby, now);
		if (verdict == Verdict::Fine) {
			player.last = text;
			player.lastAt = now;
			return verdict;
		}
		if (verdict == Verdict::Muted || verdict == Verdict::NoLobby || mRules.muteAfter == 0) {
			return verdict;
		}
		if (now - player.refusedSince > minute) {
			player.refusedSince = now;
			player.refused = 0;
		}
		if (++player.refused >= mRules.muteAfter) {
			player.refused = 0;
			player.mutedUntil = std::max(player.mutedUntil, now + mRules.muteMs);
			player.toldAt = 0; // This is news
			return Verdict::Muted;
		}
		return verdict;
	}

	bool ChatGuard::MayInvite(const std::string& account, uint64_t now) {
		return mPlayers[account].invites.TryTake(mRules.invites, now);
	}

	void ChatGuard::Mute(const std::string& account, uint64_t until) {
		mPlayers[account].mutedUntil = until;
	}

	std::string ChatGuard::Explain(const std::string& account, Verdict verdict, uint64_t now) {
		constexpr uint64_t patience = 5000; // One who writes without end is not answered without end
		auto& player = mPlayers[account];
		if (verdict == Verdict::Fine || (player.toldAt != 0 && now - player.toldAt < patience)) {
			return {};
		}
		player.toldAt = now;
		switch (verdict) {
			case Verdict::TooFast: return "(Server) Not so fast. Wait a moment, then write again.";
			case Verdict::TooLong: return "(Server) That is too long for this server.";
			case Verdict::Repeated: return "(Server) You have just written that.";
			case Verdict::Blocked: return "(Server) A word in there is not allowed here.";
			case Verdict::NoLobby: return "(Server) The lobby's chat is closed on this server.";
			case Verdict::Muted: {
				const auto left = player.mutedUntil > now ? (player.mutedUntil - now + minute - 1) / minute : 1;
				return "(Server) You are muted for " + std::to_string(left) + (left == 1 ? " more minute." : " more minutes.");
			}
			default: return {};
		}
	}

	ChatGuard::Verdict ChatGuard::Judge(Player& player, std::string_view text, bool isLobby, uint64_t now) const {
		if (player.mutedUntil > now) {
			return Verdict::Muted;
		}
		if (isLobby && !mRules.hasLobby) {
			return Verdict::NoLobby;
		}
		if (!player.messages.TryTake(mRules.messages, now)) {
			return Verdict::TooFast;
		}
		if (mRules.longest != 0 && text.size() > mRules.longest) {
			return Verdict::TooLong;
		}
		if (mRules.sameAgainMs != 0 && player.lastAt != 0 && now - player.lastAt < mRules.sameAgainMs && player.last == text) {
			return Verdict::Repeated;
		}
		return HasBlockedWord(text) ? Verdict::Blocked : Verdict::Fine;
	}

	// Whole words only: many a harmless word has a bad one in it.
	bool ChatGuard::HasBlockedWord(std::string_view text) const {
		const auto lower = ToLower(text);
		return std::ranges::any_of(mRules.blockedWords, [&](const std::string& word) {
			for (auto place = lower.find(word); place != std::string::npos; place = lower.find(word, place + 1)) {
				const auto end = place + word.size();
				if ((place == 0 || !IsInWord(lower[place - 1])) && (end == lower.size() || !IsInWord(lower[end]))) {
					return true;
				}
			}
			return false;
		});
	}

	// A server that runs for months sees many players.
	void ChatGuard::ForgetQuietOnes(uint64_t now) {
		constexpr uint64_t hour = 60 * minute;
		if (now - mTidiedAt < hour) {
			return;
		}
		mTidiedAt = now;
		std::erase_if(mPlayers, [now](const auto& entry) {
			const auto& player = entry.second;
			return player.messages.IsFull(now) && player.invites.IsFull(now) && player.mutedUntil <= now && now - player.lastAt > hour;
		});
	}
}
