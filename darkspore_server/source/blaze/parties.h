
#ifndef _BLAZE_PARTIES_HEADER
#define _BLAZE_PARTIES_HEADER

// Include
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Blaze
namespace Blaze {
	struct PartyMember {
		int64_t userId = 0;
		uint8_t place = 0;
		uint32_t joinedAt = 0;
		std::map<std::string, std::string> attributes;
		// On the way back into a level that the others are playing. Until then they and the others do not see each other.
		bool isArriving = false;
		bool isBot = false;
	};

	// Party
	// Players who stay together on the ship and fly together. The game calls it a playgroup.
	struct Party {
		uint32_t id = 0;
		int64_t leaderId = 0;
		uint32_t gameId = 0; // The match it was made in, or 0
		std::string name;
		bool isOpen = true; // Its players may invite others
		std::map<std::string, std::string> attributes;
		std::vector<PartyMember> members;
		// Who has left without these members knowing it.
		std::map<int64_t, std::vector<int64_t>> untold;

		const PartyMember* Find(int64_t userId) const;
		bool Sees(int64_t viewerId, int64_t memberId) const;
		// The members that this one sees. Who does not see the leader takes themselves for it.
		Party SeenBy(int64_t viewerId) const;
	};

	// Parties
	// Who is in which party, and who may come in: only somebody whom a member has invited. Lives on the network's thread.
	class Parties {
		public:
			static constexpr size_t mostMembers = 4;

			enum class JoinResult { Joined, AlreadyThere, NotFound, NotInvited, Full };

			static Parties& Instance();

			// A new one with this player as the leader, or the one they are in already. Players of the same match who ask
			// for a party of that match come together in one. Null when that one is full. Not kept beyond the next change.
			const Party* Create(int64_t userId, uint32_t gameId, const std::string& name, uint32_t now);

			const Party* Get(uint32_t partyId) const;
			const Party* GetOf(int64_t userId) const;

			// Invites last for this long.
			static constexpr uint32_t inviteSeconds = 120;
			bool Invite(int64_t inviterId, int64_t inviteeId, uint32_t now);
			bool HasInvited(int64_t inviterId, int64_t inviteeId, uint32_t now) const;
			// Turned down or taken back. False when there was none.
			bool EndInvite(int64_t inviterId, int64_t inviteeId);

			// What Join would answer.
			JoinResult CanJoin(uint32_t partyId, int64_t userId, uint32_t now) const;
			// The player must have left their own party.
			JoinResult Join(uint32_t partyId, int64_t userId, uint32_t now);
			// A bot comes along without an invite. False when the party is full or gone, or the bot is in one already.
			bool Bring(uint32_t partyId, int64_t botId, uint32_t now);
			// The one who has been there longest leads next, but never a bot. A party without people is gone.
			void Leave(int64_t userId);

			// This member is not told that the other one leaves, as they are about to leave too.
			void KeepUntold(int64_t memberId, int64_t leaverId);
			// They stay after all: whom they still have to hear of. Each is given once.
			std::vector<int64_t> TakeUntold(int64_t memberId);

			// This member leads their party from now on.
			void SetLeader(int64_t userId);
			void SetArriving(int64_t userId, bool isArriving);
			void SetOpen(uint32_t partyId, bool isOpen);
			void SetAttributes(uint32_t partyId, const std::map<std::string, std::string>& attributes);
			void SetMemberAttributes(int64_t userId, const std::map<std::string, std::string>& attributes);

		private:
			struct Invitation {
				uint32_t partyId;
				int64_t inviterId;
				int64_t inviteeId;
				uint32_t until;
			};

			Party* FindOf(int64_t userId);
			static bool Add(Party& party, int64_t userId, uint32_t now);

		private:
			std::map<uint32_t, Party> mParties;
			std::vector<Invitation> mInvitations;
			uint32_t mNextId = 1;
	};
}

#endif
