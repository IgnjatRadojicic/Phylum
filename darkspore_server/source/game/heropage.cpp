
// Include
#include "heropage.h"
#include "abilityscripts.h"
#include "equippeditems.h"
#include "heronumbers.h"
#include "itemroller.h"
#include "itemstattext.h"
#include "noun.h"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

// Game
namespace {
	std::string Join(const std::vector<std::string>& names) {
		std::string joined;
		for (const auto& name : names) {
			joined += (joined.empty() ? "" : ",") + name;
		}
		return joined.empty() ? "all" : joined;
	}

	SporeNet::ProfileAbility Describe(uint32_t ability) {
		SporeNet::ProfileAbility described { .id = ability };
		if (const auto* text = Game::AbilityScripts::Instance().Find(ability)) {
			described.nameKey = std::format("{:#010x}!{:#010x}", text->table, text->name);
			described.descriptionKey = std::format("{:#010x}!{:#010x}", text->table, text->description);
		}
		return described;
	}

	Game::HeroBase BaseOf(const Game::PlayerClass& heroClass) {
		namespace Key = Game::ClassAttribute;
		constexpr std::array mainStats { "Strength", "Dexterity", "Mind" }; // As PrimaryAttribute counts
		const auto mainStat = static_cast<size_t>(heroClass.GetPrimaryAttribute());
		Game::HeroBase base {
			.weaponMin = heroClass.GetWeaponMinDamage(), .weaponMax = heroClass.GetWeaponMaxDamage(),
			.mainStat = mainStat < mainStats.size() ? mainStats[mainStat] : ""
		};
		if (const auto& attributes = heroClass.GetAttributes()) {
			base.strength = attributes->GetBaseAttribute(Key::Strength);
			base.dexterity = attributes->GetBaseAttribute(Key::Dexterity);
			base.mind = attributes->GetBaseAttribute(Key::Mind);
			base.health = attributes->GetBaseAttribute(Key::Health);
			base.mana = attributes->GetBaseAttribute(Key::Mana);
			base.physicalDefense = attributes->GetBaseAttribute(Key::PhysicalDefense);
			base.energyDefense = attributes->GetBaseAttribute(Key::EnergyDefense);
			base.critical = attributes->GetBaseAttribute(Key::Critical);
		}
		return base;
	}

	const char* SlotName(Game::ItemSlot slot) {
		using Game::ItemSlot;
		switch (slot) {
			case ItemSlot::Defense: return "defense";
			case ItemSlot::Utility: return "utility";
			case ItemSlot::Weapon: return "weapon";
			case ItemSlot::Hand: return "grasper";
			case ItemSlot::Foot: return "foot";
			default: return "offense";
		}
	}

	SporeNet::ProfileItem Describe(const SporeNet::Part& part, const Game::MeasuredItem& measured) {
		const auto* piece = Game::ItemTables::Find(Game::ItemTables::Instance().parts, part.GetRigblockId());
		return {
			.slot = SlotName(measured.slot), .isDetail = part.IsFlair(), .stats = Game::ItemStatText(Game::ItemStats::Of(measured)),
			.level = part.GetLevel(), .classTypes = Join(piece->classTypes), .scienceTypes = Join(piece->scienceTypes),
			.rarity = static_cast<uint32_t>(part.GetRarity()), .rigblock = part.GetRigblockAssetHash(), .suffix = part.GetSuffixAssetHash(),
			.prefix = part.GetPrefixAssetHash(), .secondPrefix = part.GetPrefixSecondaryAssetHash(), .picture = piece->pictureKey,
			.weaponFactor = measured.slot == Game::ItemSlot::Weapon ? Game::ItemStats::WeaponScale(part.GetLevel()) : 0.f
		};
	}
}

namespace Game {
	SporeNet::HeroDetails DescribeHeroPage(const SporeNet::ProfileHero& hero, uint32_t noun, std::string descriptionKey, int64_t owner,
		const SporeNet::Parts& parts) {
		SporeNet::HeroDetails details {
			.hero = hero, .descriptionKey = std::move(descriptionKey), .owner = owner,
			.stats = "STR,0,0;DEX,0,0;MIND,0,0;HLTH,0,0;MANA,0,0;PDEF,0,0;EDEF,0,0;CRTR,0,0;", .abilityValues = "0!0,0;",
			.abilityShown = "0!0!0;", .slots = "all"
		};
		const auto asset = NounDatabase::Instance().Get(noun);
		const auto heroClass = asset ? asset->GetPlayerClassData() : nullptr;
		if (!heroClass) {
			return details;
		}

		details.weaponMin = heroClass->GetWeaponMinDamage();
		details.weaponMax = heroClass->GetWeaponMaxDamage();
		details.slots = !heroClass->HasHands() ? "no_hands" : !heroClass->HasFeet() ? "no_feet" : "all";
		// The class calls its basic attack special 1, and what it does for the whole squad its passive.
		details.abilities = {
			Describe(heroClass->GetAbility(PlayerAbility::Special1)), Describe(heroClass->GetAbility(PlayerAbility::Special2)),
			Describe(heroClass->GetAbility(PlayerAbility::Passive)), Describe(heroClass->GetAbility(PlayerAbility::Special3)),
			Describe(heroClass->GetPassiveModifier())
		};
		std::array<uint32_t, 5> abilityIds {};
		std::ranges::transform(details.abilities, abilityIds.begin(), &SporeNet::ProfileAbility::id);
		const HeroNumbers numbers(BaseOf(*heroClass), AbilityScripts::Instance());
		details.stats = numbers.GetStats();
		details.abilityValues = numbers.GetValues(abilityIds);
		details.abilityShown = numbers.GetShown(abilityIds);

		for (const auto& part : parts) {
			if (part.GetEquippedToCreatureId() != hero.id || hero.id == 0) {
				continue;
			}
			if (const auto measured = Measure(part, *heroClass)) {
				details.items.push_back(Describe(part, *measured));
			}
		}
		return details;
	}
}
