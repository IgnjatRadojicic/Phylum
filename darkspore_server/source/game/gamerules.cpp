
// Include
#include "gamerules.h"
#include "config.h"

#include "utils/log.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <type_traits>

namespace {
	// In bytes. A chat message of the game has no more.
	constexpr size_t longestWelcome = 200;

	// Not std::stof: that one reads "1,5" where the computer's language writes it so, and "1.5" as 1.
	template<typename T>
	void Take(const std::string& text, T& value, T least, T most) {
		T number {};
		const auto* end = text.data() + text.size();
		const auto [last, error] = std::from_chars(text.data(), end, number);
		if (error != std::errc() || last != end) {
			return;
		}
		if constexpr (std::is_floating_point_v<T>) {
			if (!std::isfinite(number)) {
				return;
			}
		}
		value = std::clamp(number, least, most);
	}

	void Take(const std::string& text, bool& value) {
		if (text == "true" || text == "false") {
			value = text == "true";
		}
	}
}

// Game
namespace Game {
	GameRules GameRules::Read(const std::function<std::string(std::string_view)>& value) {
		GameRules rules;
		Take(value("Experience"), rules.experience, 0.f, 100.f);
		Take(value("Dna"), rules.dna, 0.f, 100.f);
		Take(value("ItemChance"), rules.itemChance, 0.f, 20.f);
		Take(value("CrystalChance"), rules.crystalChance, 0.f, 20.f);
		Take(value("ItemRarity"), rules.itemRarity, 0.f, 10.f);
		Take(value("RunRewards"), rules.runRewards, 0.f, 10.f);
		Take(value("DailyBonus"), rules.dailyBonus);

		Take(value("EnemyHealth"), rules.enemyHealth, 0.1f, 100.f);
		Take(value("EnemyDamage"), rules.enemyDamage, 0.f, 100.f);
		Take(value("GroupSize"), rules.groupSize, 0.25f, 3.f);
		Take(value("Wanderers"), rules.wanderers, 0.f, 4.f);
		Take(value("PartyStrength"), rules.partyStrength, 0.f, 3.f);

		Take(value("Elites"), rules.elites, 0.f, 50.f);
		Take(value("EliteFirstLevel"), rules.eliteFirstLevel, 0u, 72u);
		Take(value("EliteTraits"), rules.eliteTraits, 0u, 3u);

		Take(value("HordeWaves"), rules.hordeWaves, -3, 10);
		Take(value("HordeStrength"), rules.hordeStrength, 0.25f, 3.f);
		Take(value("HordePause"), rules.hordePause, 0.f, 60.f);

		Take(value("Orbs"), rules.orbs, 0.f, 10.f);
		Take(value("OrbHealing"), rules.orbHealing, 0.f, 10.f);
		Take(value("Revivals"), rules.revivals, 0u, 50u);
		Take(value("RevivalDelay"), rules.revivalDelay, 0.f, 600.f);
		Take(value("RevivalKills"), rules.revivalKills, 0u, 200u);

		Take(value("Pvp"), rules.pvp);
		Take(value("PvpBots"), rules.pvpBots);
		Take(value("PvpDna"), rules.pvpDna, 0.f, 100.f);
		Take(value("PvpCountdown"), rules.pvpCountdown, 6.f, 60.f);
		Take(value("PvpRest"), rules.pvpRest, 1.f, 60.f);

		Take(value("SkipTutorial"), rules.skipTutorial);
		Take(value("StartDna"), rules.startDna, 0u, 1'000'000u);
		Take(value("EverythingUnlocked"), rules.everythingUnlocked);

		// The launcher has looked at it already. One that was written by hand and is too long is left out rather than cut in the middle of a letter
		if (const auto welcome = value("Welcome"); welcome.size() <= longestWelcome) {
			rules.welcome = utils::OneLine(welcome, longestWelcome);
		}
		return rules;
	}

	const GameRules& GameRules::Get() {
		static const auto rules = Read([](std::string_view name) { return Config::GetRule(name); });
		return rules;
	}

	uint32_t GameRules::WavesOf(uint32_t usual, bool isFinale) const {
		return static_cast<uint32_t>(std::max(static_cast<int32_t>(usual) + hordeWaves, isFinale ? 2 : 1));
	}
}
