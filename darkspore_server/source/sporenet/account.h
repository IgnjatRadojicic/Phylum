
#ifndef _SPORENET_ACCOUNT_HEADER
#define _SPORENET_ACCOUNT_HEADER

// Include
#include <cstdint>
#include <pugixml.hpp>

// SporeNet
namespace SporeNet {
	// Account
	struct Account {
		// The client's bar says CAPPED from this level on, as in EA's demo. One above the highest (PlayerLevels) says it never.
		static constexpr uint32_t noLevelCap = 101;

		bool tutorialCompleted = false;
		bool grantAllAccess = false;
		bool grantOnlineAccess = false;

		int64_t id = 1;

		uint32_t chainProgression = 0;
		uint32_t creatureRewards = 0;

		// The client joins these right after the login. A game does not outlive its players' login, so they are never
		// read from the file.
		uint32_t currentGameId = 0;
		uint32_t currentPlaygroupId = 0;

		uint32_t defaultDeckPveId = 1;
		uint32_t defaultDeckPvpId = 1;

		uint32_t level = 1;
		uint32_t xp = 0;
		uint32_t dna = 0;
		uint32_t avatarId = 0;

		uint32_t newPlayerInventory = 0;
		uint32_t newPlayerProgress = 0;

		uint32_t cashoutBonusTime = 0;
		uint32_t starLevel = 0;

		uint32_t unlockCatalysts = 0;
		uint32_t unlockDiagonalCatalysts = 0;
		uint32_t unlockInventory = 0; // How many items the bag holds
		uint32_t unlockFuelTanks = 0;
		uint32_t unlockPveDecks = 0;
		uint32_t unlockPvpDecks = 0;
		uint32_t unlockStats = 0;
		uint32_t unlockInventoryIdentify = 0;
		uint32_t unlockEditorFlairSlots = 0;

		uint32_t upsell = 0;

		uint32_t capLevel = noLevelCap;
		uint32_t capProgression = 0;

		void Read(const pugi::xml_node& node);
		void Write(pugi::xml_node& node) const;
		// What other players may see of it.
		void WritePublic(pugi::xml_node& node) const;
	};
}

#endif
