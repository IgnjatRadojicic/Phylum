
// Include
#include "parties.h"

#include <algorithm>

// Blaze
namespace Blaze {
	const PartyMember* Party::Find(int64_t userId) const {
		const auto found = std::ranges::find(members, userId, &PartyMember::userId);
		return found != members.end() ? &*found : nullptr;
	}

	bool Party::Sees(int64_t viewerId, int64_t memberId) const {
		const auto viewer = Find(viewerId);
		const auto member = Find(memberId);
		return viewer && member && (viewer == member || (!viewer->isArriving && !member->isArriving));
	}

	Party Party::SeenBy(int64_t viewerId) const {
		auto seen = *this;
		std::erase_if(seen.members, [&](const PartyMember& member) { return !Sees(viewerId, member.userId); });
		if (!seen.Find(leaderId)) {
			seen.leaderId = viewerId;
		}
		return seen;
	}

	Parties& Parties::Instance() {
		static Parties parties;
		return parties;
	}

	const Party* Parties::Create(int64_t userId, uint32_t gameId, const std::string& name, uint32_t now) {
		if (const auto own = GetOf(userId)) {
			return own;
		}
		if (gameId != 0) {
			const auto shared = std::ranges::find_if(mParties, [&](const auto& entry) { return entry.second.gameId == gameId; });
			if (shared != mParties.end()) {
				return Add(shared->second, userId, now) ? &shared->second : nullptr;
			}
		}

		const auto id = mNextId++;
		auto& party = mParties[id];
		party.id = id;
		party.leaderId = userId;
		party.gameId = gameId;
		party.name = name;
		Add(party, userId, now);
		return &party;
	}

	const Party* Parties::Get(uint32_t partyId) const {
		const auto found = mParties.find(partyId);
		return found != mParties.end() ? &found->second : nullptr;
	}

	const Party* Parties::GetOf(int64_t userId) const {
		return const_cast<Parties*>(this)->FindOf(userId);
	}

	Party* Parties::FindOf(int64_t userId) {
		const auto found = std::ranges::find_if(mParties, [&](const auto& entry) { return entry.second.Find(userId); });
		return found != mParties.end() ? &found->second : nullptr;
	}

	bool Parties::Invite(int64_t inviterId, int64_t inviteeId, uint32_t now) {
		const auto party = GetOf(inviterId);
		if (!party || !party->isOpen || inviterId == inviteeId || party->members.size() >= mostMembers || party->Find(inviteeId)) {
			return false;
		}
		std::erase_if(mInvitations, [&](const Invitation& invitation) {
			return invitation.until <= now || (invitation.inviterId == inviterId && invitation.inviteeId == inviteeId);
		});
		mInvitations.push_back({ party->id, inviterId, inviteeId, now + inviteSeconds });
		return true;
	}

	bool Parties::HasInvited(int64_t inviterId, int64_t inviteeId, uint32_t now) const {
		return std::ranges::any_of(mInvitations, [&](const Invitation& invitation) {
			return invitation.inviterId == inviterId && invitation.inviteeId == inviteeId && invitation.until > now;
		});
	}

	bool Parties::EndInvite(int64_t inviterId, int64_t inviteeId) {
		return std::erase_if(mInvitations, [&](const Invitation& invitation) {
			return invitation.inviterId == inviterId && invitation.inviteeId == inviteeId;
		}) > 0;
	}

	Parties::JoinResult Parties::CanJoin(uint32_t partyId, int64_t userId, uint32_t now) const {
		const auto party = Get(partyId);
		if (!party) {
			return JoinResult::NotFound;
		}
		if (party->Find(userId)) {
			return JoinResult::AlreadyThere;
		}
		const bool isInvited = std::ranges::any_of(mInvitations, [&](const Invitation& invitation) {
			return invitation.partyId == partyId && invitation.inviteeId == userId && invitation.until > now;
		});
		if (!isInvited) {
			return JoinResult::NotInvited;
		}
		return party->members.size() < mostMembers ? JoinResult::Joined : JoinResult::Full;
	}

	Parties::JoinResult Parties::Join(uint32_t partyId, int64_t userId, uint32_t now) {
		const auto result = CanJoin(partyId, userId, now);
		if (result == JoinResult::Joined) {
			Add(mParties.at(partyId), userId, now);
			std::erase_if(mInvitations, [&](const Invitation& invitation) {
				return invitation.partyId == partyId && invitation.inviteeId == userId;
			});
		}
		return result;
	}

	bool Parties::Bring(uint32_t partyId, int64_t botId, uint32_t now) {
		const auto party = mParties.find(partyId);
		if (party == mParties.end() || GetOf(botId) || !Add(party->second, botId, now)) {
			return false;
		}
		party->second.members.back().isBot = true;
		return true;
	}

	bool Parties::Add(Party& party, int64_t userId, uint32_t now) {
		for (uint8_t place = 0; place < mostMembers; ++place) {
			if (!std::ranges::contains(party.members, place, &PartyMember::place)) {
				for (auto& [_, leavers] : party.untold) {
					std::erase(leavers, userId); // Back again
				}
				party.members.push_back({ .userId = userId, .place = place, .joinedAt = now, .attributes = {} });
				return true;
			}
		}
		return false;
	}

	void Parties::Leave(int64_t userId) {
		const auto party = FindOf(userId);
		if (!party) {
			return;
		}
		// What they promised goes with them.
		std::erase_if(mInvitations, [&](const Invitation& invitation) { return invitation.inviterId == userId; });
		std::erase_if(party->members, [&](const PartyMember& member) { return member.userId == userId; });
		party->untold.erase(userId);
		const auto next = std::ranges::find(party->members, false, &PartyMember::isBot);
		if (next == party->members.end()) {
			mParties.erase(party->id);
		} else if (party->leaderId == userId) {
			party->leaderId = next->userId;
		}
	}

	void Parties::KeepUntold(int64_t memberId, int64_t leaverId) {
		if (const auto party = FindOf(memberId)) {
			party->untold[memberId].push_back(leaverId);
		}
	}

	std::vector<int64_t> Parties::TakeUntold(int64_t memberId) {
		const auto party = FindOf(memberId);
		const auto untold = party ? party->untold.extract(memberId) : decltype(Party::untold)::node_type {};
		return untold ? std::move(untold.mapped()) : std::vector<int64_t> {};
	}

	void Parties::SetLeader(int64_t userId) {
		if (const auto party = FindOf(userId)) {
			party->leaderId = userId;
		}
	}

	void Parties::SetArriving(int64_t userId, bool isArriving) {
		if (const auto party = FindOf(userId)) {
			std::ranges::find(party->members, userId, &PartyMember::userId)->isArriving = isArriving;
		}
	}

	void Parties::SetOpen(uint32_t partyId, bool isOpen) {
		if (const auto found = mParties.find(partyId); found != mParties.end()) {
			found->second.isOpen = isOpen;
		}
	}

	void Parties::SetAttributes(uint32_t partyId, const std::map<std::string, std::string>& attributes) {
		if (const auto found = mParties.find(partyId); found != mParties.end()) {
			for (const auto& [name, value] : attributes) {
				found->second.attributes[name] = value;
			}
		}
	}

	void Parties::SetMemberAttributes(int64_t userId, const std::map<std::string, std::string>& attributes) {
		if (const auto party = FindOf(userId)) {
			auto& own = std::ranges::find(party->members, userId, &PartyMember::userId)->attributes;
			for (const auto& [name, value] : attributes) {
				own[name] = value;
			}
		}
	}
}
