
#ifndef _GAME_MATCHROSTER_HEADER
#define _GAME_MATCHROSTER_HEADER

// Include
#include <array>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

// Game
namespace Game {
	// MatchRoster
	// Who belongs to a match, and in which place. The sign-in's connection writes it, and the level's connection asks it:
	// there the game only names a player, without any proof. Safe from any thread.
	class MatchRoster {
		public:
			static constexpr uint8_t mostPlayers = 4;

			// The player's place, which stays the same until they leave. Nothing when the match is full or closed. The
			// address is the one they are signed in from. The first to join is the host. A bot has no address.
			std::optional<uint8_t> Join(int64_t userId, const std::string& address, bool isBot = false);
			void Leave(int64_t userId);

			// Their connection broke. The place stays theirs, but nobody waits for them until they are back.
			void SetAway(int64_t userId, bool isAway);
			bool IsAway(int64_t userId) const;

			// The place of a player who connects to the level, or nothing if they do not belong there, or connect from
			// somewhere else than they signed in from.
			std::optional<uint8_t> Enter(int64_t userId, const std::string& address) const;

			bool Has(int64_t userId) const;
			bool IsBot(int64_t userId) const;
			// The one who made the match. Nobody takes that over when they leave.
			bool IsHost(int64_t userId) const;
			// Whether one of the players is signed in from there.
			bool HasAddress(const std::string& address) const;
			// Nobody there, or only bots and such as are away.
			bool IsEmpty() const;
			std::vector<int64_t> GetUsers() const;
			// The places of those who are not away, one bit each.
			uint8_t GetPlaces() const;
			std::optional<uint8_t> GetPlace(int64_t userId) const;

			// The match goes on with those it has. Only they may still join, as after a lost connection.
			void Close();
			bool IsOpen() const;

		private:
			struct Member {
				int64_t userId = 0;
				std::string address;
				bool isAway = false;
				bool isBot = false;
			};

			std::optional<uint8_t> Find(int64_t userId) const;

		private:
			mutable std::mutex mMutex;
			std::array<std::optional<Member>, mostPlayers> mMembers;
			std::optional<int64_t> mHost;
			bool mIsOpen = true;
	};
}

#endif
