
#ifndef _GAME_PLAYER_HEADER
#define _GAME_PLAYER_HEADER

// Include
#include "predefined.h"
#include "character.h"
#include "catalyst.h"
#include "noun.h"
#include "featurelocks.h"
#include "overdrive.h"
#include "herogear.h"

#include <functional>
#include <tuple>

// Game
namespace Game {
	// PlayerDataBits
	namespace PlayerDataBits {
		enum : uint8_t {
			DataSetup = 0,
			CurrentDeckIndex,
			QueuedDeckIndex,
			CharacterData,
			PlayerIndex,
			Team,
			PlayerOnlineId,
			Status,
			StatusProgress,
			CurrentCreatureId,
			EnergyPoints,
			OverdriveActive,
			DNA,
			CrystalData,
			CrystalBonuses,
			Level,
			Experience,
			ChainProgression,
			LockCamera,
			LockOverdrive,
			LockCrystals,
			LockAbilityMin,
			LockDeckIndexMin,
			DeckScore,
			Count
		};
	}

	// PlayerUpdateBits
	enum PlayerUpdateBits {
		// Characters (creatures)
		CharacterBits = 1 << 0,
		CharacterLeft = CharacterBits << 0,
		CharacterCenter = CharacterBits << 1,
		CharacterRight = CharacterBits << 2,
		CharacterMask = CharacterLeft | CharacterCenter | CharacterRight,

		// Crystals (catalysts)
		CrystalBits = 1 << 3,
		CrystalTopLeft = CrystalBits << 0,
		CrystalTopCenter = CrystalBits << 1,
		CrystalTopRight = CrystalBits << 2,
		CrystalMidLeft = CrystalBits << 3,
		CrystalMidCenter = CrystalBits << 4,
		CrystalMidRight = CrystalBits << 5,
		CrystalBottomLeft = CrystalBits << 6,
		CrystalBottomCenter = CrystalBits << 7,
		CrystalBottomRight = CrystalBits << 8,
		CrystalMask = CrystalTopLeft | CrystalTopCenter | CrystalTopRight |
			CrystalMidLeft | CrystalMidCenter | CrystalMidRight |
			CrystalBottomLeft | CrystalBottomCenter | CrystalBottomRight,

		// Player data
		PlayerBits = 1 << 12,

		// Mask
		Mask = CharacterMask | CrystalMask | PlayerBits
	};

	// Player
	class Player {
		public:
			Player(Instance& instance, const SporeNet::UserPtr& user, uint8_t playerIndex);

			const SporeNet::UserPtr& GetUser() const;
			// Played by the server, from the first level on.
			bool IsBot() const;

			uint64_t GetOnlineId() const;
			uint8_t GetId() const;

			uint32_t GetCurrentDeckIndex() const;
			std::shared_ptr<PlayerClass> GetCreatureClass(uint8_t creatureIndex) const;
			uint32_t GetAbilityId(uint8_t creatureIndex, uint8_t abilityIndex) const;
			uint32_t GetAbilityRank(uint8_t creatureIndex, uint8_t abilityIndex) const;
			// What the hero on the field wears.
			const HeroGear& GetDeployedGear() const;
			bool IsAbilityLocked(uint8_t abilityIndex) const;
			// Its hero has fallen. The client refuses it by itself (0x4e3c8d).
			bool IsSquadAbilityGone(uint8_t abilityIndex) const;
			// From the levels' scripts, for a new player.
			void UnlockNextAbility();
			void UnlockCrystals();
			void UnlockSecondHero();
			// Whether the squad has a hero there, and the player may play it already.
			bool IsHeroOpen(uint32_t index) const;
			// Open and not fallen, as the client asks before a swap (0x9c2b30).
			bool CanBringIn(uint32_t index) const;
			void UnlockOverdrive();
			void UnlockEverything();

			// Its changes reach the client with the next update, energy in steps it can draw.
			const Overdrive& GetOverdrive() const;
			void ChangeOverdrive(const std::function<void(Overdrive&)>& change);

			void Setup();
			// Sends again who the player is, for those who were not there yet.
			void Introduce();
			// Everything about them, for one who comes into a running level.
			void Describe();
			void TellLocks();

			void GetStatus(uint32_t& status, float& progress) const;
			void SetStatus(uint32_t status, float progress);
			// Sent to the client, which then keeps its camera still (nPlayer.LockCamera).
			void SetCameraLocked(bool locked);

			ObjectPtr GetCharacterObject(uint32_t index) const;
			ObjectPtr GetDeployedCharacterObject() const;

			bool SwapCharacter(uint32_t index);

			// After a swap the player has to wait before the next (0x9c2b30). Losing a hero ends the wait.
			bool CanSwap(uint64_t now) const;
			void StartSwapWait(uint64_t now);
			void EndSwapWait();
			// What the client is told of a hero's health and mana: the one on the field, or any of the squad.
			bool SyncCharacterData();
			bool SyncCharacterData(uint32_t characterIndex);

			SporeNet::SquadPtr GetSquad() const;
			// The last level this player has finished. The ship says something only about new ones.
			void SetChainProgression(uint32_t level);

			// The heroes' objects go with their world. The next squad brings new ones.
			void LeaveWorld();

			// The hero has beamed out. Until the next world the player has nobody in the level.
			void Undeploy();
			bool HasLivingHero() const;

			void SetSquad(const SporeNet::SquadPtr& squad);

			const Character& GetCharacter(uint32_t index) const;

			static constexpr uint32_t noCatalystSlot = 0xFFFFFFFF;
			uint32_t GetOpenCatalystSlot() const;
			// Whether the player has bought this slot of the grid.
			bool IsCatalystSlotOpen(uint32_t index) const;
			// Which lines of the grid have three of a colour.
			const std::array<bool, 8>& GetCatalystLines() const;
			Catalyst GetCatalyst(uint32_t index) const;
			void SetCatalyst(const Catalyst& crystal, uint32_t index);

			uint16_t GetUpdateBits() const;
			// Kept in the account, which is saved with the next thing worth it and at the end of a level.
			void AddDNA(uint32_t amount);

			uint32_t GetLevel() const;
			// What the player sees, whether it is in the account already or not. True when it reaches a new level.
			bool ShowExperience(uint32_t total);

			void SetUpdateBits(uint16_t bits);
			void ResetUpdateBits();

			void WriteTo(RakNet::BitStream& stream) const;
			void WriteReflection(RakNet::BitStream& stream) const;

		private:
			bool NeedUpdate() const;

			void SetCharacter(Character&& character, uint32_t index, const HeroGear& gear);
			// The client draws every place of the squad, and crashes on one without a hero (0x41f950). So those get
			// the looks of another, and are locked.
			void FillEmptyPlaces();
			uint32_t CountPlayableHeroes() const;
			void TellAbilityRanks();
			void SetSwapReadyAt(uint64_t time);

			void UpdateCatalystBonuses();

		private:
			Instance& mInstance;

			SporeNet::UserPtr mUser;
			SporeNet::SquadPtr mSquad;

			std::array<ObjectPtr, 3> mCharacterObjects;
			bool mIsUndeployed = false;
			std::array<Character, 3> mCharacterData;
			std::array<HeroGear, 3> mGear;
			std::array<Catalyst, 9> mCatalysts {};
			std::array<bool, 8> mCatalystBonuses { false };
			Overdrive mOverdrive;
			FeatureLocks mLocks;

			uint64_t mPlayerOnlineId = 0;

			uint32_t mStatus = 0;
			uint32_t mCurrentCreatureId = 0;
			uint32_t mAvatarLevel = 0;
			uint32_t mChainProgression = 0;
			uint32_t mDeckScore = 0;

			uint64_t mSwapReadyAt = 0;

			int32_t mCurrentDeckIndex = 0;
			int32_t mQueuedDeckIndex = 0;
			int32_t mDNA = 0;

			float mStatusProgress = 0.f;
			// The energy the client was last told.
			float mSentEnergy = 0.f;
			float mAvatarXP = 0.f;

			uint8_t mPlayerIndex = 0;
			uint8_t mTeam = 0;

			bool mbDataSetup = false; // The PvP lobby and its victory animation wait until all players have it (0x9BF0E0). In the campaign the level then looks capped.
			bool mLockCamera = false;

			std::bitset<PlayerDataBits::Count> mDataBits;
			uint16_t mUpdateBits = 0;

			friend class Instance;
	};

	using PlayerPtr = std::shared_ptr<Player>;
}

#endif
