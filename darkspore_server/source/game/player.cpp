
// Include
#include "player.h"
#include "arenalimits.h"
#include "playerlevels.h"
#include "crystalgrid.h"
#include "equippeditems.h"

#include "instance.h"
#include "modifiersystem.h"
#include "objectmanager.h"

#include "sporenet/user.h"
#include "sporenet/herolook.h"

#include "utils/functions.h"

#include "raknet/types.h"

#include <algorithm>
#include <ranges>

// Game
namespace Game {
	// Player
	Player::Player(Instance& instance, const SporeNet::UserPtr& user, uint8_t playerIndex) : mInstance(instance), mUser(user) {
		mPlayerIndex = playerIndex;
		mDataBits.set(PlayerDataBits::PlayerIndex);

		mChainProgression = user->get_account().chainProgression;
		mDataBits.set(PlayerDataBits::ChainProgression);

		// Some data bits to clear out data from previous missions. Heroes need none: each new
		// character sends all its fields in its own update.
		mDataBits.set(PlayerDataBits::CrystalData);
		mDataBits.set(PlayerDataBits::CrystalBonuses);

		//
		Setup();
	}

	const SporeNet::UserPtr& Player::GetUser() const {
		return mUser;
	}

	bool Player::IsBot() const {
		return mUser && mUser->IsBot();
	}

	uint64_t Player::GetOnlineId() const {
		return mPlayerOnlineId;
	}

	uint8_t Player::GetId() const {
		return mPlayerIndex;
	}

	uint32_t Player::GetCurrentDeckIndex() const {
		return mCurrentDeckIndex;
	}

	std::shared_ptr<PlayerClass> Player::GetCreatureClass(uint8_t creatureIndex) const {
		if (creatureIndex >= 3) {
			creatureIndex = 0;
		}
		if (!mSquad) {
			return nullptr;
		}

		const auto lock = mUser->Lock();
		const auto& creatureIds = mSquad->GetCreatureIds();
		const auto& creature = mUser->GetCreatureById(creatureIds[creatureIndex]);
		if (!creature) {
			return nullptr;
		}

		const auto& noun = NounDatabase::Instance().Get(creature->GetNoun());
		if (!noun) {
			return nullptr;
		}
		return noun->GetPlayerClassData();
	}

	uint32_t Player::GetAbilityId(uint8_t creatureIndex, uint8_t abilityIndex) const {
		// creature_templates.json has no ability data, the real ids live in the player classes.
		// specialAbility1 is the basic attack on every hero class.
		switch (abilityIndex) {
			case 0: case 2: case 3: {
				const auto playerClass = GetCreatureClass(creatureIndex);
				if (!playerClass) {
					return 0;
				}

				switch (abilityIndex) {
					case 0: return playerClass->GetAbility(PlayerAbility::Special1);
					case 2: return playerClass->GetAbility(PlayerAbility::Special2);
					case 3: return playerClass->GetAbility(PlayerAbility::Special3);
				}
				break;
			}

			case 6: case 7: case 8: {
				const auto playerClass = GetCreatureClass(abilityIndex - 6);
				if (playerClass) {
					return playerClass->GetAbility(PlayerAbility::Passive);
				}
				break;
			}
		}

		return 0;
	}

	uint32_t Player::GetAbilityRank(uint8_t creatureIndex, uint8_t abilityIndex) const {
		// A squad ability has the rank its own hero's items give it, whoever is on the field.
		const size_t owner = abilityIndex >= 6 ? abilityIndex - 6 : creatureIndex;
		return owner < mGear.size() ? mGear[owner].GetAbilityRank(GetAbilityId(creatureIndex, abilityIndex)) : 1;
	}

	const HeroGear& Player::GetDeployedGear() const {
		return mGear[std::min<size_t>(mCurrentDeckIndex, mGear.size() - 1)];
	}

	bool Player::IsAbilityLocked(uint8_t abilityIndex) const {
		return !mLocks.IsAbilityOpen(abilityIndex, mCurrentDeckIndex);
	}

	bool Player::IsSquadAbilityGone(uint8_t abilityIndex) const {
		if (abilityIndex < 6 || abilityIndex >= 6 + mCharacterObjects.size()) {
			return false;
		}
		const auto& owner = mCharacterObjects[abilityIndex - 6];
		return owner && owner->IsDead();
	}

	void Player::UnlockNextAbility() {
		mLocks.UnlockNextAbility();
		TellLocks();
	}

	void Player::UnlockCrystals() {
		mLocks.UnlockCrystals();
		TellLocks();
	}

	void Player::UnlockSecondHero() {
		mLocks.UnlockSecondHero();
		TellLocks();
	}

	void Player::UnlockOverdrive() {
		ChangeOverdrive([](Overdrive& overdrive) { overdrive.Unlock(); });
		TellLocks();
	}

	void Player::UnlockEverything() {
		mLocks = FeatureLocks();
		UnlockOverdrive();
	}

	void Player::TellLocks() {
		mDataBits.set(PlayerDataBits::LockAbilityMin);
		mDataBits.set(PlayerDataBits::LockCrystals);
		mDataBits.set(PlayerDataBits::LockOverdrive);
		mDataBits.set(PlayerDataBits::LockDeckIndexMin);
		SetUpdateBits(PlayerUpdateBits::PlayerBits);
	}

	const Overdrive& Player::GetOverdrive() const {
		return mOverdrive;
	}

	void Player::ChangeOverdrive(const std::function<void(Overdrive&)>& change) {
		const bool wasActive = mOverdrive.IsActive();
		const bool couldStart = mOverdrive.CanStart();
		change(mOverdrive);

		// The bar drains every tick. A hundredth of it is a step the player can see, and full or
		// started has to be told at once: the client asks for an Overdrive only from a full bar.
		constexpr float smallestStep = Overdrive::Capacity / 100;
		const bool changedState = wasActive != mOverdrive.IsActive() || couldStart != mOverdrive.CanStart();
		if (!changedState && std::abs(mOverdrive.GetEnergy() - mSentEnergy) < smallestStep) {
			return;
		}
		mSentEnergy = mOverdrive.GetEnergy();
		mDataBits.set(PlayerDataBits::EnergyPoints);
		mDataBits.set(PlayerDataBits::OverdriveActive);
		SetUpdateBits(PlayerUpdateBits::PlayerBits);
	}

	void Player::SetCameraLocked(bool locked) {
		if (mLockCamera != locked) {
			mLockCamera = locked;
			mDataBits.set(PlayerDataBits::LockCamera);
			SetUpdateBits(PlayerUpdateBits::PlayerBits);
		}
	}

	void Player::SetChainProgression(uint32_t level) {
		mChainProgression = level;
		mDataBits.set(PlayerDataBits::ChainProgression);
		SetUpdateBits(PlayerUpdateBits::PlayerBits);
	}

	void Player::LeaveWorld() {
		mCharacterObjects.fill(nullptr);
		mIsUndeployed = false;
	}

	void Player::Undeploy() {
		mIsUndeployed = true;
	}

	bool Player::HasLivingHero() const {
		// One that is still locked cannot come onto the field: in the tutorial it kept a fallen squad waiting for good.
		const auto open = std::min<size_t>(mCharacterObjects.size(), mLocks.GetOpenHeroes());
		return std::ranges::any_of(mCharacterObjects | std::views::take(open), [](const auto& hero) { return hero && !hero->IsDead(); });
	}

	void Player::Setup() {
		SetStatus(0, 0.f);

		const auto* arena = mInstance.GetArena();
		mTeam = static_cast<uint8_t>(arena ? arena->GetTeams().GetTeam(mUser->get_id()).value_or(ArenaTeams::Team::First) : ArenaTeams::Team::First);
		mbDataSetup = arena != nullptr;
		mPlayerOnlineId = mUser->get_id();
		mLockCamera = false;

		const auto& accountData = mUser->get_account();
		mAvatarLevel = accountData.level;
		mDNA = accountData.dna;
		ShowExperience(accountData.xp);

		// The first levels open everything bit by bit, but nothing would open it in a PvP match.
		if (!arena) {
			mLocks = mInstance.IsTutorial() ? FeatureLocks::InTutorial() : FeatureLocks::After(accountData.chainProgression);
			if (FeatureLocks::IsOverdriveLockedAfter(accountData.chainProgression)) {
				mOverdrive.Lock();
			}
		}
		Introduce();
	}

	void Player::Introduce() {
		mDataBits.set(PlayerDataBits::DataSetup);
		mDataBits.set(PlayerDataBits::Team);
		mDataBits.set(PlayerDataBits::PlayerOnlineId);
		mDataBits.set(PlayerDataBits::LockCamera);
		mDataBits.set(PlayerDataBits::Level);
		mDataBits.set(PlayerDataBits::DNA);
		mDataBits.set(PlayerDataBits::Experience);
		TellLocks();
	}

	void Player::Describe() {
		mDataBits.set();
		for (auto& character : mCharacterData) {
			character.Describe();
		}
		SetUpdateBits(PlayerUpdateBits::Mask);
	}

	void Player::GetStatus(uint32_t& status, float& progress) const {
		status = mStatus;
		progress = mStatusProgress;
	}

	void Player::SetStatus(uint32_t status, float progress) {
		mStatus = status;
		mStatusProgress = progress;

		mDataBits.set(PlayerDataBits::Status);
		mDataBits.set(PlayerDataBits::StatusProgress);

		SetUpdateBits(PlayerUpdateBits::PlayerBits);
	}

	ObjectPtr Player::GetCharacterObject(uint32_t index) const {
		if (index >= mCharacterObjects.size()) {
			return nullptr;
		}
		return mCharacterObjects[index];
	}

	ObjectPtr Player::GetDeployedCharacterObject() const {
		return mIsUndeployed ? nullptr : GetCharacterObject(GetCurrentDeckIndex());
	}

	bool Player::SwapCharacter(uint32_t index) {
		mCurrentDeckIndex = index;
		mDataBits.set(PlayerDataBits::CurrentDeckIndex);

		SetUpdateBits(PlayerUpdateBits::PlayerBits);
		return true;
	}

	bool Player::CanSwap(uint64_t now) const {
		const auto hero = GetDeployedCharacterObject();
		return now >= mSwapReadyAt && !(hero && hero->GetAttributeValue(AttributeType::SwapDisabled) > 0);
	}

	void Player::StartSwapWait(uint64_t now) {
		// Timed in films of the original: 11 swaps, 14.85 s in the middle.
		constexpr uint64_t wait = 15000;
		SetSwapReadyAt(now + wait);
	}

	void Player::EndSwapWait() {
		SetSwapReadyAt(0);
	}

	void Player::SetSwapReadyAt(uint64_t time) {
		mSwapReadyAt = time;
		for (uint32_t i = 0; i < mCharacterData.size(); ++i) {
			mCharacterData[i].SetDeployCooldown(time);
			SetUpdateBits(PlayerUpdateBits::CharacterBits << i);
		}
	}

	bool Player::SyncCharacterData() {
		return SyncCharacterData(GetCurrentDeckIndex());
	}

	bool Player::SyncCharacterData(uint32_t characterIndex) {
		const auto characterObject = GetCharacterObject(characterIndex);
		if (!characterObject) {
			return false;
		}

		auto& characterData = mCharacterData[characterIndex];
		characterData.SetHealth(characterObject->GetHealth());
		characterData.SetMaxHealth(characterObject->GetMaxHealth());
		characterData.SetMana(characterObject->GetMana());
		characterData.SetMaxMana(characterObject->GetMaxMana());

		SetUpdateBits(PlayerUpdateBits::CharacterBits << characterIndex);
		return true;
	}

	SporeNet::SquadPtr Player::GetSquad() const {
		return mSquad;
	}

	void Player::SetSquad(const SporeNet::SquadPtr& squad) {
		const auto lock = mUser->Lock();
		// A copy: what is done to the squad on the ship meanwhile is for the next level.
		mSquad = squad ? std::make_shared<SporeNet::Squad>(*squad) : nullptr;

		mCurrentDeckIndex = 0;
		mQueuedDeckIndex = 0;

		if (mSquad) {
			// mDeckScore = mSquad->GetScore();

			uint32_t creatureIndex = 0;
			for (uint32_t creatureId : mSquad->GetCreatureIds()) {
				Character character;
				HeroGear gear;

				const auto& creature = mUser->GetCreatureById(creatureId);
				if (creature) {
					character.SetNoun(creature->GetNoun());
					character.SetVersion(creature->GetLook().version);
					character.SetCreatureType(static_cast<uint32_t>(creature->GetType()));
					character.SetGearScore(creature->GetGearScore());
					character.SetGearScoreFlattened(creature->GetGearScoreFlattened());
					if (const auto& heroClass = GetCreatureClass(static_cast<uint8_t>(creatureIndex))) {
						gear = GetHeroGear(mUser->get_parts(), creatureId, *heroClass);
					}
				} else {
					character.SetNoun(0);
					character.SetVersion(0);
					character.SetCreatureType(static_cast<uint32_t>(SporeNet::CreatureType::Unknown));
					character.SetGearScore(0.f);
					character.SetGearScoreFlattened(0.f);
				}

				SetCharacter(std::move(character), creatureIndex, gear);
				mGear[creatureIndex] = std::move(gear);
				creatureIndex++;
			}
			TellAbilityRanks();
			FillEmptyPlaces();
			TellLocks();
		} else {
			mDeckScore = 0;
		}

		mDataBits.set(PlayerDataBits::CurrentDeckIndex);
		mDataBits.set(PlayerDataBits::QueuedDeckIndex);
		mDataBits.set(PlayerDataBits::DeckScore);

		SetUpdateBits(PlayerUpdateBits::PlayerBits);
	}

	void Player::FillEmptyPlaces() {
		const auto isEmpty = [](const Character& character) { return character.GetNoun() == 0; };
		const auto hero = std::ranges::find_if_not(mCharacterData, isEmpty);
		if (hero == mCharacterData.end()) {
			return;
		}
		auto looks = *hero;
		looks.mAbilityRanks.fill(0);
		std::ranges::replace_if(mCharacterData, isEmpty, looks);
	}

	uint32_t Player::CountPlayableHeroes() const {
		const auto last = std::find_if(mCharacterObjects.rbegin(), mCharacterObjects.rend(), [](const ObjectPtr& hero) { return hero != nullptr; });
		const auto places = static_cast<size_t>(mCharacterObjects.rend() - last);
		const auto open = mLocks.GetOpenHeroes();
		return places == 0 || places == mCharacterObjects.size() ? open : std::min(open, static_cast<uint32_t>(places));
	}

	bool Player::IsHeroOpen(uint32_t index) const {
		return index < mLocks.GetOpenHeroes() && GetCharacterObject(index);
	}

	bool Player::CanBringIn(uint32_t index) const {
		return IsHeroOpen(index) && !GetCharacterObject(index)->IsDead();
	}

	void Player::TellAbilityRanks() {
		for (uint8_t hero = 0; hero < mCharacterData.size(); ++hero) {
			auto& ranks = mCharacterData[hero].mAbilityRanks;
			for (uint8_t slot = 0; slot < ranks.size(); ++slot) {
				ranks[slot] = GetAbilityRank(hero, slot);
			}
			// The client keeps a hero's own squad ability here as well (Darkspin's ability_rank.go).
			ranks[4] = GetAbilityRank(hero, 6 + hero);
		}
	}

	const Character& Player::GetCharacter(uint32_t index) const {
		return mCharacterData[index];
	}

	void Player::SetCharacter(Character&& character, uint32_t index, const HeroGear& gear) {
		if (index >= mCharacterData.size()) {
			return;
		}

		auto& characterRef = mCharacterData[index];
		characterRef = std::move(character);

		auto& characterObject = mCharacterObjects[index];
		if (characterObject) {
			// Of the squad before, which another choice in the PvP lobby replaces
			mInstance.GetModifiers().EndAll(characterObject->GetId());
			characterObject->MarkForDeletion();
		}
		if (characterRef.mNounId != 0) {
			characterObject = mInstance.GetObjectManager().Create(characterRef.mNounId);
		} else {
			characterObject = nullptr;
		}

		if (characterObject) {
			const auto heroId = mSquad ? mSquad->GetCreatureIds()[index] : 0;
			characterRef.mAssetId = SporeNet::HeroPictures::LookOf(heroId, characterRef.GetVersion(), characterRef.mNounId);
			characterObject->SetAssetId(characterRef.mAssetId);
			characterRef.mAbilityPoints = 10;

			const float limitScale = HeroGear::LimitScale(mUser->get_account().unlockStats);
			if (mInstance.GetArena()) {
				characterObject->PutOn(gear, ArenaLimits::LimitScale(limitScale), ArenaLimits::extraHealth);
			} else {
				characterObject->PutOn(gear, limitScale);
			}
			for (uint8_t i = 0; i < gear.GetValues().size(); ++i) {
				characterRef.mPartAttributes.SetValue(i, gear.GetValues()[i]);
			}

			// The object worked these out from its class and gear.
			characterRef.SetMaxHealth(characterObject->GetMaxHealth());
			characterRef.SetHealth(characterObject->GetHealth());
			characterRef.SetMaxMana(characterObject->GetMaxMana());
			characterRef.SetMana(characterObject->GetMana());

			characterObject->SetTeam(mTeam);
			characterObject->SetHasCollision(true);
			characterObject->SetPlayerIndex(mPlayerIndex);
		} else {
			characterRef.mAssetId = 0;
		}

		SetUpdateBits(PlayerUpdateBits::CharacterBits << index);
	}

	uint32_t Player::GetOpenCatalystSlot() const {
		for (uint32_t i = 0; i < mCatalysts.size(); ++i) {
			if (mCatalysts[i].GetNounId() == 0 && IsCatalystSlotOpen(i)) {
				return i;
			}
		}
		return noCatalystSlot;
	}

	bool Player::IsCatalystSlotOpen(uint32_t index) const {
		return CrystalGrid::IsOpen(index, mUser->get_account().unlockCatalysts);
	}

	const std::array<bool, 8>& Player::GetCatalystLines() const {
		return mCatalystBonuses;
	}

	void Player::AddDNA(uint32_t amount) {
		const auto lock = mUser->Lock();
		auto& account = mUser->get_account();
		account.dna += amount;
		mDNA = account.dna;
		mDataBits.set(PlayerDataBits::DNA);
		SetUpdateBits(PlayerUpdateBits::PlayerBits);
	}

	uint32_t Player::GetLevel() const {
		return mAvatarLevel;
	}

	bool Player::ShowExperience(uint32_t total) {
		// The client works the bar out from the total (0x9c3350).
		mAvatarXP = static_cast<float>(total);
		mDataBits.set(PlayerDataBits::Experience);
		SetUpdateBits(PlayerUpdateBits::PlayerBits);

		// Accounts made for testing have a level above their experience.
		const auto level = PlayerLevels::Of(total);
		if (level <= mAvatarLevel) {
			return false;
		}
		mAvatarLevel = level;
		mDataBits.set(PlayerDataBits::Level);
		return true;
	}

	Catalyst Player::GetCatalyst(uint32_t index) const {
		if (index >= mCatalysts.size()) {
			return Catalyst();
		}
		return mCatalysts[index];
	}

	void Player::SetCatalyst(const Catalyst& catalyst, uint32_t index) {
		if (index < mCatalysts.size()) {
			mCatalysts[index] = catalyst;
			SetUpdateBits(PlayerUpdateBits::CrystalBits << index);

			// This crashes the client, probably because it updates raw data and not reflection dataa
			// mDataBits.set(PlayerDataBits::CrystalData);

			UpdateCatalystBonuses();
		}
	}

	uint16_t Player::GetUpdateBits() const {
		return mUpdateBits;
	}

	void Player::SetUpdateBits(uint16_t bits) {
		mUpdateBits |= bits;
	}

	void Player::ResetUpdateBits() {
		mUpdateBits = 0;
		mDataBits.reset();
		for (auto& character : mCharacterData) {
			character.ResetUpdateBits();
		}
	}

	void Player::WriteTo(RakNet::BitStream& stream) const {
		using RakNet::bytes_to_bits;
		using RakNet::ReallocateStream;

		constexpr auto size = bytes_to_bits(0x14B8);

		auto writeOffset = ReallocateStream(stream, size);

		stream.SetWriteOffset(writeOffset);
		Write(stream, mbDataSetup);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x0004));
		Write(stream, mStatus);
		Write(stream, mStatusProgress);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x000C));
		Write(stream, mCurrentDeckIndex);
		Write(stream, mQueuedDeckIndex);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x0018));
		for (const auto& character : mCharacterData) {
			character.WriteTo(stream);
		}

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x1278));
		Write(stream, mPlayerIndex);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x1280));
		Write(stream, mPlayerOnlineId);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x12DC));
		Write(stream, mTeam);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x12E0));
		Write(stream, mCurrentCreatureId);
		Write(stream, mOverdrive.GetEnergy());

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x12EC));
		Write(stream, mOverdrive.IsActive());

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x12F0));
		Write(stream, mDNA);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x12F8));
		Write(stream, mAvatarXP);
		Write(stream, mAvatarLevel);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x1304));
		Write(stream, mChainProgression);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x133C));
		for (const auto& catalyst : mCatalysts) {
			catalyst.WriteTo(stream);
		}

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x13CC));
		for (auto bonus : mCatalystBonuses) {
			Write(stream, bonus);
		}

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x1408));
		Write(stream, mLockCamera);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x140C));
		Write(stream, mDeckScore);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x1414));
		Write(stream, mOverdrive.IsLocked());
		Write(stream, mLocks.AreCrystalsLocked());

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x1418));
		Write(stream, mLocks.GetOpenAbilities());

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x1420));
		Write(stream, CountPlayableHeroes());

		stream.SetWriteOffset(writeOffset + size);
	}

	void Player::WriteReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<24> reflector(stream);
		reflector.begin();
		if (mDataBits.any()) {
			if (mDataBits.test(0)) { reflector.write<0>(mbDataSetup); }
			if (mDataBits.test(1)) { reflector.write<1>(mCurrentDeckIndex); }
			if (mDataBits.test(2)) { reflector.write<2>(mQueuedDeckIndex); }
			// Field 3 (the heroes) is never sent. The client reads it as 3 records of 0x5e8 bytes, and a
			// raw record holds the noun as a pointer, so sending it broke the hero nouns and every field
			// after it. Each hero goes in its own character update instead.
			if (mDataBits.test(4)) { reflector.write<4>(mPlayerIndex); }
			if (mDataBits.test(5)) { reflector.write<5>(mTeam); }
			if (mDataBits.test(6)) { reflector.write<6>(mPlayerOnlineId); }
			if (mDataBits.test(7)) { reflector.write<7>(mStatus); }
			if (mDataBits.test(8)) { reflector.write<8>(mStatusProgress); }
			if (mDataBits.test(9)) { reflector.write<9>(mCurrentCreatureId); }
			if (mDataBits.test(10)) { reflector.write<10>(mOverdrive.GetEnergy()); }
			if (mDataBits.test(11)) { reflector.write<11>(mOverdrive.IsActive()); }
			if (mDataBits.test(12)) { reflector.write<12>(mDNA); }
			if (mDataBits.test(13)) { reflector.write<13>(mCatalysts); }
			if (mDataBits.test(14)) { reflector.write<14>(mCatalystBonuses); }
			if (mDataBits.test(15)) { reflector.write<15>(mAvatarLevel); }
			if (mDataBits.test(16)) { reflector.write<16>(mAvatarXP); }
			if (mDataBits.test(17)) { reflector.write<17>(mChainProgression); }
			if (mDataBits.test(18)) { reflector.write<18>(mLockCamera); }
			if (mDataBits.test(19)) { reflector.write<19>(mOverdrive.IsLocked()); }
			if (mDataBits.test(20)) { reflector.write<20>(mLocks.AreCrystalsLocked()); }
			if (mDataBits.test(21)) { reflector.write<21>(mLocks.GetOpenAbilities()); }
			if (mDataBits.test(22)) { reflector.write<22>(CountPlayableHeroes()); }
			if (mDataBits.test(23)) { reflector.write<23>(mDeckScore); }
		}
		reflector.end();
	}

	bool Player::NeedUpdate() const {
		return (mUpdateBits & PlayerUpdateBits::Mask) || mDataBits.any();
	}

	void Player::UpdateCatalystBonuses() {
		const bool hasDiagonals = mUser->get_account().unlockDiagonalCatalysts != 0;
		for (size_t line = 0; line < CrystalGrid::lineCount; ++line) {
			const auto& [first, second, third] = CrystalGrid::lines[line];
			// Each pair, since a crystal of all colours goes with any two.
			mCatalystBonuses[line] = (line < CrystalGrid::firstDiagonal || hasDiagonals)
				&& mCatalysts[first].MatchingColor(mCatalysts[second])
				&& mCatalysts[first].MatchingColor(mCatalysts[third])
				&& mCatalysts[second].MatchingColor(mCatalysts[third]);
		}

		mDataBits.set(PlayerDataBits::CrystalBonuses);
		SetUpdateBits(PlayerUpdateBits::PlayerBits);
	}
}
