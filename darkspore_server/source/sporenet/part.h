
#ifndef _SPORENET_PART_HEADER
#define _SPORENET_PART_HEADER

// Include
#include "accountchange.h"
#include "partrarity.h"
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>
#include <pugixml.hpp>
#include "utils/json.h"

// SporeNet
namespace SporeNet {
	// MarketStatus
	// As the client's shop reads it (0x435820).
	enum class MarketStatus : uint8_t {
		Owned = 0,
		Offered = 1,
		Sold = 2 // And still there to buy back
	};

	// Part
	class Part {
		public:
			static std::string_view GetName(uint16_t id);

			Part(uint32_t rigblock);
			Part(const pugi::xml_node& node);
			Part(rapidjson::Value& object);

			bool Read(const pugi::xml_node& node);
			void Write(pugi::xml_node& node) const;
			void WriteApi(pugi::xml_node& node, uint32_t index, bool offer) const;

			bool Read(rapidjson::Value& object);
			rapidjson::Value Write(rapidjson::Document::AllocatorType& allocator, uint32_t index, bool api = false) const;

			std::string_view GetName() const;

			// Which of its player's items this is, 0 for none's.
			uint32_t GetId() const { return mId; }

			// What the game calls it. An edited hero's picture names the worn items by it, and the hero page
			// finds them by nothing else (0x4ce400).
			uint64_t GetReference() const { return static_cast<uint64_t>(mOrigin) << 32 | mId; }
			// The number of the item that the game means.
			static uint32_t IdOf(std::string_view reference);

			uint16_t GetRigblockId() const { return mRigblockAssetId; }
			uint16_t GetPrefixId() const { return mPrefixAssetId; }
			uint16_t GetPrefixSecondaryId() const { return mPrefixSecondaryAssetId; }
			uint16_t GetSuffixId() const { return mSuffixAssetId; }

			MarketStatus GetMarketStatus() const { return mMarketStatus; }
			uint32_t GetEquippedToCreatureId() const { return mEquippedToCreatureId; }
			bool IsFlair() const { return mIsFlair; }

			// Whether it fills a place in the inventory.
			bool TakesRoom() const { return !mIsFlair && mMarketStatus == MarketStatus::Owned && mEquippedToCreatureId == 0; }

			uint64_t GetTimestamp() const;

			uint32_t GetRigblockAssetHash() const;
			uint32_t GetPrefixAssetHash() const;
			uint32_t GetPrefixSecondaryAssetHash() const;
			uint32_t GetSuffixAssetHash() const;

			uint16_t GetLevel() const;
			PartRarity GetRarity() const;

			void SetRigblock(uint16_t rigblock);
			void SetPrefix(uint16_t prefix, bool secondary = false);
			void SetSuffix(uint16_t suffix);

			void SetCreationDate(uint64_t timestamp);
			void SetCost(uint32_t cost);
			void SetLevel(uint16_t level);
			void SetRarity(PartRarity rarity);
			void SetMarketStatus(MarketStatus marketStatus);
			void SetStatus(uint8_t status);
			void SetUsage(uint8_t usage);
			void SetIsFlair(bool flair);

		private:
			uint64_t mTimestamp = 0;

			uint32_t mRigblockAssetHash = 0;
			uint32_t mPrefixAssetHash = 0;
			uint32_t mPrefixSecondaryAssetHash = 0;
			uint32_t mSuffixAssetHash = 0;
			uint32_t mCost = 0;
			uint32_t mId = 0;
			uint32_t mOrigin = 0;
			uint32_t mEquippedToCreatureId = 0;

			uint16_t mRigblockAssetId = 0;
			uint16_t mPrefixAssetId = 0;
			uint16_t mPrefixSecondaryAssetId = 0;
			uint16_t mSuffixAssetId = 0;
			uint16_t mLevel = 0;

			PartRarity mRarity = PartRarity::Basic;
			MarketStatus mMarketStatus = MarketStatus::Owned;
			uint8_t mStatus = 0;
			uint8_t mUsage = 0;

			bool mIsFlair = false;

			friend class Parts;
	};

	// Parts
	class Parts {
		public:
			decltype(auto) begin() { return mItems.begin(); }
			decltype(auto) begin() const { return mItems.begin(); }
			decltype(auto) end() { return mItems.end(); }
			decltype(auto) end() const { return mItems.end(); }

			auto& data() { return mItems; }
			const auto& data() const { return mItems; }

			size_t size() const { return mItems.size(); }
			bool empty() const { return mItems.empty(); }

			// Null if there is no item with the number.
			Part* Find(uint32_t id);

			// Gives the item the next free number. Nobody wears it yet.
			void AddPart(Part part);

			// Takes everything off a hero and puts these on. Changes nothing if one is not the player's to put on.
			bool Equip(uint32_t creatureId, std::span<const uint32_t> ids);
			// What Equip would cost: the price of its level for each item that was never worn. The rest is free, and nothing comes back for what is
			// taken off. As the editor counts it (0x4cfbb0, 0x9cd3d0).
			uint32_t PriceOfWearing(uint32_t creatureId, std::span<const uint32_t> ids) const;

			// Takes it from the player for good. The game still shows it until it asks for the list again.
			ChangeAnswer Take(uint32_t id);
			// Whether it was taken since the player signed in.
			bool WasTaken(uint32_t id) const;

			// What the player sold is gone for good.
			void ForgetSold();

			void Read(const pugi::xml_node& node);
			void Write(pugi::xml_node& node) const;
			void WriteApi(pugi::xml_node& node, bool offer) const;

		private:
			std::vector<Part> mItems;
			std::vector<uint32_t> mTaken;
			uint32_t mLastId = 0; // Never given twice, or the client would take one item for another
			uint32_t mOrigin = 0; // The upper half of the items' references: 0 but for a profile from Darkspin, whose number it had there
	};
}

#endif
