
// Include
#include "rewarddrops.h"
#include "catalyst.h"
#include "crystaltable.h"
#include "dropsource.h"
#include "dropthrower.h"
#include "gamerules.h"
#include "instance.h"
#include "itemlevel.h"
#include "itemroller.h"
#include "lua.h"
#include "newitems.h"
#include "object.h"
#include "objectmanager.h"
#include "ownedpart.h"
#include "player.h"
#include "serverevent.h"

#include "sporenet/user.h"
#include "utils/functions.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <utility>

// Game
namespace {
	constexpr uint64_t saveDNAWithin = 2000;

	float Chance() {
		return utils::random::get(0.f, 1.f);
	}

	bool Includes(uint32_t types, Game::DropType type) {
		return (types & std::to_underlying(type)) != 0;
	}

	// The light on the ground, in the colour of the item's rarity.
	const char* ContainerNoun(SporeNet::PartRarity rarity) {
		constexpr std::array<const char*, 4> nouns {
			"loot_container_white.Noun", "loot_container_green.Noun", "Loot_Drop.Noun", "loot_container_purple.Noun"
		};
		return nouns[std::min<size_t>(std::to_underlying(rarity), nouns.size() - 1)];
	}

	void MakeClickable(Game::Object& object, const char* ability) {
		const auto& interactable = object.CreateInteractableData();
		interactable->SetAbility(utils::hash_id(ability));
		interactable->SetUsesAllowed(1);
	}
}

namespace Game {
	RewardDrops::RewardDrops(Instance& game) : mGame(game), mOdds(Chance) {}

	void RewardDrops::Drop(const Object& source, const Object* finder, uint32_t types) {
		const auto difficulty = mGame.GetChainData().GetLevelIndex();
		// Each of them gets a copy of what drops, so a bot in the party must not make it more.
		const auto players = static_cast<uint32_t>(std::ranges::count_if(mGame.GetPlayers(), [](const auto& entry) { return !entry.second->IsBot(); }));
		const auto type = DropSource::TypeOf(mGame, source);
		const auto worth = DropSource::WorthOf(mGame, source) + (source.IsElite() ? DropOdds::eliteBonus : 0);
		const auto luck = [finder](AttributeType attribute) { return finder ? finder->GetAttributeValue(attribute) : 0.f; };

		const auto& rules = GameRules::Get();

		DropThrower thrower(mGame, source);
		if (Includes(types, DropType::Catalysts) && difficulty >= DropOdds::crystalFirstDifficulty) {
			const float chance = DropOdds::CrystalChance(worth, luck(AttributeType::CrystalFind)) * rules.crystalChance;
			for (uint32_t left = mOdds.CrystalTries(type, players); left > 0; --left) {
				if (Chance() < chance) {
					DropRandomCrystal(thrower);
				}
			}
		}
		if (Includes(types, DropType::DNA)) {
			const auto usual = mOdds.DNA(worth, difficulty, luck(AttributeType::DNADropped));
			if (const auto amount = static_cast<uint32_t>(std::lround(static_cast<float>(usual) * rules.dna)); amount > 0) {
				DropDNA(thrower, amount);
			}
		}
		if (Includes(types, DropType::Loot)) {
			const float chance = DropOdds::ItemChance(worth, players, luck(AttributeType::LootFind)) * rules.itemChance;
			for (uint32_t left = mOdds.ItemTries(type, players); left > 0; --left) {
				if (Chance() < chance) {
					DropItem(thrower, type == NpcType::Boss);
				}
			}
		}
	}

	void RewardDrops::DropOne(const Object& source, DropType type) {
		DropThrower thrower(mGame, source);
		if (type == DropType::Catalysts) {
			DropRandomCrystal(thrower);
		} else if (type == DropType::DNA) {
			DropDNA(thrower, 1);
		} else if (type == DropType::Loot) {
			DropItem(thrower, false);
		}
	}

	void RewardDrops::DropRandomCrystal(DropThrower& thrower) {
		// A gift on 1-3 is already one of 1-4 (0xa0bb10).
		const auto level = ItemLevel::Step(std::max(mGame.GetChainData().GetLevelIndex(), DropOdds::crystalFirstDifficulty));
		if (const auto* entry = CrystalTable::Instance().Pick(level, Chance)) {
			DropCrystal(thrower, Catalyst(entry->noun, static_cast<uint16_t>(level)));
		}
	}

	void RewardDrops::DropCrystal(DropThrower& thrower, const Catalyst& crystal) {
		const auto object = mGame.GetObjectManager().Create(crystal.GetNounId());
		if (!object || !object->GetNoun()) {
			return;
		}
		object->CreateLootData()->SetCatalystLevel(crystal.GetLevel());
		MakeClickable(*object, "PickUpCrystal");
		const auto at = thrower.Throw(object);
		mGame.GetLua().Trace(std::format("CRYSTAL object={} noun={} level={} at={:.1f},{:.1f},{:.1f}", object->GetId(),
			object->GetNoun()->GetName(), crystal.GetLevel(), at.x, at.y, at.z));
	}

	void RewardDrops::DropDNA(DropThrower& thrower, uint32_t amount) {
		const auto object = mGame.GetObjectManager().Create(utils::hash_id("DNA.Noun"));
		if (!object || !object->GetNoun()) {
			return;
		}
		object->CreateLootData()->SetDNAAmount(static_cast<float>(amount));
		const auto at = thrower.Throw(object);
		mDNA.push_back({ object->GetId(), amount, mGame.GetTime() + DropThrower::flightMs, LevelTrigger(DropSource::TouchArea(*object), at, 0.f) });
		mGame.GetLua().Trace(std::format("DNA object={} amount={} at={:.1f},{:.1f},{:.1f}", object->GetId(), amount, at.x, at.y, at.z));
	}

	void RewardDrops::DropItem(DropThrower& thrower, bool isFromBoss) {
		const auto difficulty = mGame.GetChainData().GetLevelIndex();
		const auto rarity = mOdds.ItemRarity(ItemLevel::World(difficulty), GameRules::Get().itemRarity);
		const ItemRoller roller(ItemTables::Instance(), [](size_t count) { return utils::random::get<size_t>(0, count - 1); },
			NewItems::AreFor(mGame.GetPlayers()));
		const auto rolled = roller.Roll(difficulty, ItemLevel::Of(difficulty, rarity, 0, isFromBoss), rarity);
		if (!rolled) {
			mGame.GetLua().Trace(std::format("ITEM none difficulty={} rarity={}", difficulty, std::to_underlying(rarity)));
			return;
		}

		const auto object = mGame.GetObjectManager().Create(utils::hash_id(ContainerNoun(rarity)));
		if (!object || !object->GetNoun()) {
			return;
		}
		const auto part = MakeOwnedPart(*rolled);
		const auto& loot = object->CreateLootData();
		loot->SetId(++mLastItemId);
		loot->SetInstanceId(mLastItemId);
		loot->SetPart(part);
		MakeClickable(*object, "PickUpLoot");
		mItems.insert_or_assign(object->GetId(), part);

		ServerEvent event;
		event.mServerEventDef = utils::hash_id("loot_spawn.ServerEventDef");
		event.mPosition = thrower.GetFrom();
		const auto at = thrower.Throw(object);
		mGame.SendServerEvent(event);
		mGame.GetLua().Trace(std::format("ITEM object={} part={:#010x} level={} rarity={} at={:.1f},{:.1f},{:.1f}", object->GetId(),
			part.GetRigblockAssetHash(), part.GetLevel(), std::to_underlying(rarity), at.x, at.y, at.z));
	}

	void RewardDrops::Update() {
		const auto now = mGame.GetTime();
		SaveFoundDNA(now);
		if (mDNA.empty()) {
			return;
		}
		const auto visitors = mGame.GetHeroVisitors();
		std::erase_if(mDNA, [&](LyingDNA& dna) {
			const auto object = mGame.GetObjectManager().Get(dna.object);
			if (!object || object->IsMarkedForDeletion()) {
				return true;
			}
			if (now < dna.landsAt || dna.trigger.Update(visitors, now).entered.empty()) {
				return false;
			}
			GiveDNA(dna.amount);
			mSaveDNAAt = mSaveDNAAt.value_or(now + saveDNAWithin);
			object->MarkForDeletion();
			return true;
		});
	}

	// The finds of a moment together, since a save writes the whole account.
	void RewardDrops::SaveFoundDNA(uint64_t now) {
		if (!mSaveDNAAt || now < *mSaveDNAAt) {
			return;
		}
		mSaveDNAAt.reset();
		for (const auto& [_, player] : mGame.GetPlayers()) {
			if (const auto& user = player->GetUser()) {
				user->Save();
			}
		}
	}

	void RewardDrops::GiveDNA(uint32_t amount) {
		for (const auto& [_, player] : mGame.GetPlayers()) {
			player->AddDNA(amount);
			mGame.ReportFoundDNA(*player, amount);
			if (const auto hero = player->GetDeployedCharacterObject()) {
				ServerEvent event;
				event.mServerEventDef = utils::hash_id("dna_pickup.ServerEventDef");
				event.mObjectId = hero->GetId();
				event.mTextValue = static_cast<int32_t>(amount);
				mGame.SendServerEvent(event);
			}
			mGame.GetLua().Trace(std::format("DNA taken player={} amount={}", player->GetId(), amount));
		}
	}

	void RewardDrops::TakeItem(Player& player, Object& item) {
		const auto entry = mItems.find(item.GetId());
		if (entry == mItems.end()) {
			return;
		}
		const auto part = std::move(entry->second);
		mItems.erase(entry);

		mGame.GetLua().Trace(std::format("ITEM taken player={} part={:#010x}", player.GetId(), part.GetRigblockAssetHash()));
		// One picks it up and each gets their own, like the DNA. Our own rule: nobody has to race a friend for an item.
		for (const auto& [_, owner] : mGame.GetPlayers()) {
			if (!owner->IsBot()) {
				GiveItem(*owner, part);
			}
		}
	}

	void RewardDrops::GiveItem(const Player& player, const SporeNet::Part& part) {
		if (const auto& user = player.GetUser()) {
			const auto lock = user->Lock();
			user->TakePart(part);
			user->Save();
		}
		ClientEvent event;
		event.SetLootPickup(player.GetId(), part);
		mGame.SendClientEvent(event);
	}

	bool RewardDrops::SetFirstItemTaken() {
		return std::exchange(mIsFirstItemTaken, true) || mGame.GetChainData().GetLevelIndex() != 1;
	}

	void RewardDrops::TakeCrystal(Player& player, Object& crystal) {
		const auto& loot = crystal.GetLootData();
		if (!loot || !crystal.GetNoun() || crystal.IsMarkedForDeletion()) {
			return;
		}
		const auto slot = player.GetOpenCatalystSlot();
		if (slot == Player::noCatalystSlot) {
			ClientEvent event;
			event.SetCatalystsFull(player.GetId());
			mGame.SendClientEvent(event);
			return;
		}
		const Catalyst catalyst(crystal.GetNoun()->GetName(), static_cast<uint16_t>(loot->GetCatalystLevel()));
		player.SetCatalyst(catalyst, slot);
		mGame.SendCatalystPickup(player, slot, catalyst);
		mGame.GetCrystalEffects().Refresh(player);
		crystal.MarkForDeletion();
		mGame.GetLua().Trace(std::format("CRYSTAL taken player={} slot={} noun={}", player.GetId(), slot, crystal.GetNoun()->GetName()));
	}

	void RewardDrops::PutDownCrystal(Player& player, uint32_t slot) {
		const auto hero = player.GetDeployedCharacterObject();
		const auto catalyst = player.GetCatalyst(slot);
		if (!hero || !catalyst) {
			return;
		}
		player.SetCatalyst(Catalyst(), slot);
		mGame.GetCrystalEffects().Refresh(player);
		DropThrower thrower(mGame, *hero);
		DropCrystal(thrower, catalyst);
	}
}
