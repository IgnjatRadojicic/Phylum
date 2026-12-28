
#ifndef _BLAZE_CHATGUARD_HEADER
#define _BLAZE_CHATGUARD_HEADER

// Include
#include "utils/ratelimit.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

// Blaze
namespace Blaze {
	// What the host of a server allows in the chat. As it is here, everything: that is for a home.
	struct ChatRules {
		utils::RateLimit::Rule messages;
		utils::RateLimit::Rule invites;
		size_t longest = 0; // 0: as long as the game allows
		uint64_t sameAgainMs = 0; // The same words again only after so long
		uint32_t muteAfter = 0; // So many refused messages in a minute. 0: never by itself
		uint64_t muteMs = 0;
		bool hasLobby = true;
		std::vector<std::string> blockedWords; // In small letters

		// As the host writes them, with a comma between.
		static std::vector<std::string> ReadWords(std::string_view text);
	};

	// ChatGuard
	// Whether a player's message goes out. Not for more than one thread.
	class ChatGuard {
		public:
			enum class Verdict { Fine, TooFast, TooLong, Repeated, Blocked, NoLobby, Muted };

			explicit ChatGuard(ChatRules rules = {}) : mRules(std::move(rules)) {}

			Verdict Check(const std::string& account, std::string_view text, bool isLobby, uint64_t now);
			bool MayInvite(const std::string& account, uint64_t now);

			// By an admin. Until 0: may write again.
			void Mute(const std::string& account, uint64_t until);

			// For the player who wrote. Empty if there is nothing to say, or they were told a moment ago.
			std::string Explain(const std::string& account, Verdict verdict, uint64_t now);

		private:
			struct Player {
				utils::RateLimit messages;
				utils::RateLimit invites;
				std::string last;
				uint64_t lastAt = 0;
				uint64_t mutedUntil = 0;
				uint64_t refusedSince = 0;
				uint32_t refused = 0;
				uint64_t toldAt = 0;
			};

			Verdict Judge(Player& player, std::string_view text, bool isLobby, uint64_t now) const;
			bool HasBlockedWord(std::string_view text) const;
			void ForgetQuietOnes(uint64_t now);

			ChatRules mRules;
			std::map<std::string, Player> mPlayers;
			uint64_t mTidiedAt = 0;
	};
}

#endif
