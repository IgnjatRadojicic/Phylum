
// Include
#include "cashout.h"

#include "raknet/types.h"

#include <algorithm>

// Game
namespace Game {
	// CashOutData
	void CashOutData::WriteTo(RakNet::BitStream& stream) const {
		constexpr auto size = RakNet::bytes_to_bits(0x2C8);
		const auto start = RakNet::ReallocateStream(stream, size);

		RakNet::Write<uint32_t>(stream, planetsCompleted);
		for (const auto value : { &PlayerReward::dna, &PlayerReward::startXp, &PlayerReward::finalXp,
			&PlayerReward::goldMedals, &PlayerReward::silverMedals, &PlayerReward::bronzeMedals }) {
			for (const auto& player : players) {
				RakNet::Write<uint32_t>(stream, player.*value);
			}
		}
		for (const auto chance : { &CashOutOdds::rare, &CashOutOdds::epic }) {
			for (const auto& player : players) {
				RakNet::Write<uint32_t>(stream, player.odds.*chance);
			}
		}

		stream.SetWriteOffset(start + RakNet::bytes_to_bits(0x84));
		for (const auto& player : players) {
			RakNet::Write<uint8_t>(stream, player.hasDailyBonus ? 1 : 0);
		}

		// Four items of 0x24 bytes each for every player.
		for (uint32_t player = 0; player < players.size(); ++player) {
			const auto& items = players[player].items;
			for (uint32_t slot = 0; slot < std::min<size_t>(items.size(), CashOutRules::mostItems); ++slot) {
				const auto& [part, roll] = items[slot];
				stream.SetWriteOffset(start + RakNet::bytes_to_bits(0x88 + 0x90 * player + 0x24 * slot + 0x08));
				RakNet::Write<uint32_t>(stream, part.GetRigblockAssetHash());
				RakNet::Write<uint32_t>(stream, part.GetSuffixAssetHash());
				RakNet::Write<uint32_t>(stream, part.GetPrefixAssetHash());
				RakNet::Write<uint32_t>(stream, part.GetPrefixSecondaryAssetHash());
				RakNet::Write<uint32_t>(stream, part.GetLevel());
				RakNet::Write<uint32_t>(stream, static_cast<uint32_t>(part.GetRarity()));
				RakNet::Write<uint32_t>(stream, roll);
			}
		}

		stream.SetWriteOffset(start + size);
	}
}
