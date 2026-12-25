
#ifndef _BLAZE_COMPONENT_PLAYGROUPS_HEADER
#define _BLAZE_COMPONENT_PLAYGROUPS_HEADER

// Include
#include "blaze/component.h"
#include "blaze/parties.h"
#include "blaze/tdf.h"
#include "game/botbrain.h"
#include "predefined.h"

#include <functional>

// SporeNet
namespace SporeNet { class User; }

// Blaze
namespace Blaze {
	// PlaygroupsComponent
	// The party on the ship: what the client asks about it, and what its members are told (docs/party.md).
	class PlaygroupsComponent : public Component {
		public:
			enum : uint16_t { Id = 0x06 };

			// Why somebody is no longer in it.
			enum class LeaveReason : uint8_t { Left, Disconnected, Kicked };

			uint16_t GetId() const override;

			std::string_view GetName() const override;
			std::string_view GetReplyPacketName(uint16_t command) const override;
			std::string_view GetNotificationPacketName(uint16_t command) const override;

			bool ParsePacket(Request& request) override;

			// Tells everybody, the one who leaves too, but not those who move on into a match together. Does nothing for a
			// player without a party.
			static void Leave(int64_t userId, LeaveReason reason);

			// Shows a player who is in the level again and their party to each other. For any thread.
			static void ComeBack(int64_t userId, uint32_t gameId);
			// Their level ended before they were back in it: they never met the party. Only on the network's thread.
			static void StayAway(int64_t userId);
			// Their match is over for them. If they never came as far as its party, they hear now who has left the ship's. Only
			// on the network's thread.
			static void StayBehind(int64_t userId);

			// A bot that is in no party and no match.
			static SporeNet::UserPtr TakeBot(Game::BotBrain::Skill skill);
			// The bot joins without being asked. False when it cannot.
			static bool SeatBot(const SporeNet::User& bot, uint32_t partyId);
			// Tells the party that the bot is there.
			static void ShowBot(const SporeNet::User& bot, uint32_t partyId);

		private:
			static void CreatePlaygroup(Request& request);
			static void DestroyPlaygroup(Request& request);
			static void JoinPlaygroup(Request& request);
			static void LeavePlaygroup(Request& request);
			static void SetPlaygroupAttributes(Request& request);
			static void SetMemberAttributes(Request& request);
			static void KickPlaygroupMember(Request& request);
			static void SetPlaygroupJoinControls(Request& request);
			static void LookupPlaygroupInfo(Request& request);

			// The party that the request names, if it comes from one of its members.
			static const Party* GetOwnParty(const Request& request);
			// The answer to a player who is now in it, and what they and the others are told.
			static void ReplyJoined(Request& request, const Party& party);
			// The bots of a match move on into its party, as the clients of its players do by themselves.
			static void BringBotsOf(const Game::Instance& game, uint32_t partyId);
			static void TellJoined(const SporeNet::User& user, const Party& party);
			// Tells the others that this player is there now, and all of them who the other is.
			static void TellOfEachOther(const SporeNet::User& user, const Party& party);
			static void TellMemberJoined(int64_t userId, const Party& party, const PartyMember& member);
			static void TellLeader(int64_t userId, const Party& party);
			static void TellRemoved(int64_t userId, uint32_t partyId, int64_t memberId, LeaveReason reason);

			static void WriteInfo(TDF::Packet& packet, const Party& party);
			static void WriteMember(TDF::Packet& packet, const Party& party, const PartyMember& member);

			static void Tell(int64_t userId, uint16_t command, const std::function<void(TDF::Packet&)>& write);
			// Something about this member, to those who see them. TellAll is for what is about the party.
			static void TellAbout(int64_t memberId, const Party& party, uint16_t command, const std::function<void(TDF::Packet&)>& write);
			static void TellAll(const Party& party, uint16_t command, const std::function<void(TDF::Packet&)>& write);
	};
}

#endif
