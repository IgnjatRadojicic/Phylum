
// Include
#include "heronumbers.h"

#include "attackerdamage.h"
#include "difficultytuning.h"
#include "magicnumbers.h"
#include "statshares.h"

#include "utils/functions.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

// Game
namespace {
	using Game::AttributeType;

	struct Stat {
		std::string_view key;  // As the client writes it
		std::string_view name; // In the scripts' nAttributeType
		AttributeType type;
		float Game::HeroBase::* base;
	};

	// In the order the page expects
	constexpr std::array stats {
		Stat { "STR", "Strength", AttributeType::Strength, &Game::HeroBase::strength },
		Stat { "DEX", "Dexterity", AttributeType::Dexterity, &Game::HeroBase::dexterity },
		Stat { "MIND", "Mind", AttributeType::Mind, &Game::HeroBase::mind },
		Stat { "HLTH", "MaxHealth", AttributeType::MaxHealth, &Game::HeroBase::health },
		Stat { "MANA", "MaxMana", AttributeType::MaxMana, &Game::HeroBase::mana },
		Stat { "PDEF", "PhysicalDefense", AttributeType::PhysicalDefense, &Game::HeroBase::physicalDefense },
		Stat { "EDEF", "EnergyDefense", AttributeType::EnergyDefense, &Game::HeroBase::energyDefense },
		Stat { "CRTR", "CriticalRating", AttributeType::CriticalRating, &Game::HeroBase::critical }
	};

	// All that the descriptions of the 100 heroes' abilities name. One with a dot is another ability's. The least comes
	// before the most: the page writes them in this order.
	constexpr std::array<std::string_view, 121> tokens {
		"amount", "auraRadius", "auraRange", "baseProjectiles", "baseShots", "buffAmount", "buffDuration", "chainIncrease", "chainLength", "channelDuration",
		"cooldownPercent", "currentAttackBonus", "currentMoveBonus", "curseBonus", "damage", "damageBoost", "damageBoostPercent", "damageCap",
		"damageIncrease", "damagePercent", "damageRadius", "damageReduction", "damagereduction", "debuffDuration", "debuffImmunityDuration",
		"deflectionIncrease", "diameter", "distance", "dodgePercent", "dotDuration", "duration", "enrageCost", "enragePercent", "fireAuraDuration",
		"hasteAmount", "healReduction", "healing", "healingReduction", "lastHitMinDamage", "lastHitMaxDamage", "lifedrain", "lifetime",
		"minBonusDamage", "maxBonusDamage", "maxCountAttacks", "minDamage", "maxDamage", "minHealing", "maxHealing", "maxMoveSpeed",
		"minSecondaryDamage", "maxSecondaryDamage", "maxStackCount", "maxStacks", "missileCount", "modDuration", "movementHaste", "movementSlow",
		"nearbyDeathDistance", "numOrbs", "numProjectiles", "percent", "percentToHeal", "petDuration", "petMinDamage", "petMaxDamage", "poolDuration",
		"projectileSpeedBonus", "radius", "range", "rootDuration", "shockChance", "shockDuration", "silenceDuration", "slowDuration", "slowPercent", "spawnMax", "speedDebuff",
		"stacks", "stealthCooldown", "stunDuration", "tauntRadius", "tauntduration", "timeout", "timer", "vulnerability", "vulnerabilityDuration",
		"usesPerStun", "vulnerabilityPercent", "weakenAmount",
		"AfflictionCurse.damage", "AfflictionCurse.duration", "BeastPetCastRes.resHealth", "BeastPetDebuff.vulnerability",
		"BeastPetDebuff.vulnerabilityMax", "BeastPetRage.damageIncreasePercent", "BeastPetRage.healDuration", "BeastPetRage.healingPercent",
		"BeastPetRoarTaunt.duration", "EnergySentinelVulnerability.damageIncrease", "Enrage.damage", "Enrage.duration", "Enrage.healing",
		"FireRavagerBurn.dotDamage", "FireRavagerBurn.dotDuration", "GravityStormModifier.duration", "GravityStormModifier.minDamage",
		"GravityStormModifier.maxDamage", "LifePlague.damage", "LifePlagueSpread.damage", "LightningTempest_PassiveCritBuff.percent",
		"PlasmaSentinelBurn.dotDamage", "PlasmaSentinelBurn.duration", "PoisonNovaModifier.damage", "PoisonNovaModifier.dotDuration",
		"RavagerPoison.damage", "RavagerPoison.maxStacks", "SporogenesisHot.duration", "SporogenesisHot.healing", "SpritePetHeal.minHealing",
		"SpritePetHeal.maxHealing"
	};

	// How the hero's stats change a number (0x43a9d0): the least of a hit is rounded, the most rounded up.
	enum class Kind { Plain, LeastDamage, MostDamage, Healing };

	Kind KindOf(std::string_view token) {
		constexpr std::array<std::string_view, 6> least {
			"minDamage", "dotMinDamage", "lastHitMinDamage", "minBonusDamage", "minSecondaryDamage", "petMinDamage"
		};
		constexpr std::array<std::string_view, 8> most {
			"damage", "maxDamage", "dotDamage", "dotMaxDamage", "lastHitMaxDamage", "maxBonusDamage", "maxSecondaryDamage", "petMaxDamage"
		};
		constexpr std::array<std::string_view, 3> healing { "healing", "minHealing", "maxHealing" };
		return std::ranges::contains(least, token) ? Kind::LeastDamage : std::ranges::contains(most, token) ? Kind::MostDamage
			: std::ranges::contains(healing, token) ? Kind::Healing : Kind::Plain;
	}

	// Which number stands for an ability, and in what unit (0x4cece0)
	struct Shown {
		std::string_view stat; // In nAbilityPrimaryStat
		std::string_view unit;
		std::string_view first;
		std::string_view second;
	};
	constexpr std::array shownStats {
		Shown { "Damage", "DMG", "minDamage", "maxDamage" }, Shown { "Radius", "METERS", "radius", "" },
		Shown { "Duration", "SECONDS", "duration", "" }, Shown { "BuffDuration", "SECONDS", "duration", "" },
		Shown { "DebuffDuration", "SECONDS", "duration", "" }, Shown { "Healing", "HEAL", "minHealing", "maxHealing" },
		Shown { "ChannelDuration", "SECONDS", "channelDuration", "" }, Shown { "PetDamage", "DMG", "petMinDamage", "petMaxDamage" },
		Shown { "SingleDamage", "DMG", "damage", "" }, Shown { "SingleHealing", "HEAL", "healing", "" },
		Shown { "DamagePerSecond", "DPS", "damage", "" }, Shown { "HealingPerSecond", "HPS", "healing", "" }, Shown { "Percent", "PCT", "percent", "" }
	};

	// The client rounds a half to the even number: Goliath's Arc Weld does 24.5 and says 24.
	std::string Whole(float value) {
		return std::to_string(std::lrint(value));
	}

	// One place after the point, if it needs one (0x438d90)
	std::string Short(float value) {
		const auto tenths = std::lrint(value * 10);
		return tenths % 10 == 0 ? std::to_string(tenths / 10) : std::format("{:.1f}", static_cast<float>(tenths) / 10);
	}

	const Game::StatShares& Shares() {
		static const Game::StatShares shares(Game::MagicNumbers::Game());
		return shares;
	}
}

namespace Game {
	HeroNumbers::HeroNumbers(HeroBase base, const AbilityScripts& scripts) :
		mBase(std::move(base)), mScripts(scripts),
		mHero { .weaponMin = mBase.weaponMin, .weaponMax = mBase.weaponMax,
			.attribute = [this](const std::string& name) { return GetAttribute(name); } } {}

	float HeroNumbers::GetAttribute(std::string_view name) const {
		const auto& numbers = MagicNumbers::Game();
		if (name == "DefenseRatingPerPercent") {
			return DifficultyTuning::Game().GetRatingConversion(1); // It grows with the level that is played
		}
		if (name == "DodgePercentCap" || name == "ResistPercentCap") {
			return name == "DodgePercentCap" ? numbers.dodgePercentCap : numbers.resistPercentCap;
		}
		const auto stat = std::ranges::find(stats, name.empty() ? std::string_view(mBase.mainStat) : name, &Stat::name);
		if (stat == stats.end()) {
			return 0;
		}
		const float base = mBase.*stat->base;
		const auto share = Shares().For(stat->type);
		if (!share) {
			return base;
		}
		const auto primary = std::ranges::find(stats, share->primary, &Stat::type);
		return StatShares::Value(*share, base, mBase.*primary->base);
	}

	std::string HeroNumbers::GetStats() const {
		std::string text;
		for (const auto& stat : stats) {
			const float base = mBase.*stat.base;
			text += std::format("{},{},{};", stat.key, Whole(base), Whole(GetAttribute(stat.name) - base));
		}
		return text;
	}

	float HeroNumbers::GetScale(const std::string& scalingAttribute, float coefficient) const {
		return AttackerDamage::PrimaryScale(GetAttribute(scalingAttribute), MagicNumbers::Game().primaryAttributeIgnoreAmount, coefficient);
	}

	std::optional<std::string> HeroNumbers::GetValue(uint32_t ability, std::string_view token, bool isBasic) const {
		if (const auto dot = token.find('.'); dot != std::string_view::npos) {
			ability = utils::hash_id(std::string(token.substr(0, dot)).c_str());
			token.remove_prefix(dot + 1);
			isBasic = false;
		}
		auto value = mScripts.GetNumber(ability, std::string(token), mHero);
		if (!value) {
			return std::nullopt;
		}
		const auto kind = KindOf(token);
		if (kind == Kind::Plain) {
			return Short(*value);
		}
		const auto traits = mScripts.GetTraits(ability);
		if (kind == Kind::Healing) {
			return Whole(*value * GetScale(traits.scalingAttribute, traits.healingCoefficient));
		}
		// A basic attack does no less than the weapon (0x9e5b10).
		if (isBasic) {
			value = std::max(*value, kind == Kind::LeastDamage ? mHero.weaponMin : mHero.weaponMax);
		}
		const float scaled = *value * GetScale(traits.scalingAttribute, traits.damageCoefficient);
		return Whole(kind == Kind::LeastDamage ? scaled : std::ceil(scaled));
	}

	std::string HeroNumbers::GetValues(std::span<const uint32_t> abilities) const {
		std::string text;
		for (size_t i = 0; i < abilities.size(); ++i) {
			text += std::format("{}!0,0;", abilities[i]); // The page stops at an ability without any
			for (const auto token : tokens) {
				if (const auto value = GetValue(abilities[i], token, i == 0)) {
					text += std::format("{}!{},{};", abilities[i], token, *value);
				}
			}
		}
		return text;
	}

	std::string HeroNumbers::GetShown(std::span<const uint32_t> abilities) const {
		std::string text;
		for (const auto ability : abilities) {
			const auto traits = mScripts.GetTraits(ability);
			const auto source = traits.shownFrom.empty() ? "" : traits.shownFrom + ".";
			const auto& known = traits.shownFrom.empty() ? traits : mScripts.GetTraits(utils::hash_id(traits.shownFrom.c_str()));
			// An ability that does not say so shows its damage.
			const auto shown = std::ranges::find(shownStats, known.shownAs.empty() ? "Damage" : known.shownAs, &Shown::stat);
			if (shown == shownStats.end()) {
				text += std::format("{}!0!0;", ability);
				continue;
			}
			text += std::format("{}!{}!{}{}", ability, shown->unit, source, shown->first);
			text += shown->second.empty() ? ";" : std::format(",{}{};", source, shown->second);
		}
		return text;
	}
}
