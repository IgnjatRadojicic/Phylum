
// Include
#include "squadoverdrive.h"

#include "aicontrol.h"
#include "instance.h"
#include "lua.h"
#include "noun.h"
#include "object.h"
#include "passivemodifiers.h"
#include "player.h"

#include "utils/functions.h"

#include <format>

// Game
namespace Game {
	namespace {
		constexpr uint8_t squadSize = 3;

		// Approximate: the original amounts were only on EA's servers (nothing in the client adds to
		// the bar). These are Darkspin's, chosen there too: 84 minions fill it, or 21 larger enemies.
		constexpr float minionEnergy = 5.f;
		constexpr float largerEnemyEnergy = 20.f;

		float EnergyFor(NpcType type) {
			switch (type) {
				case NpcType::Minion: return minionEnergy;
				case NpcType::Special:
				case NpcType::Boss:
				case NpcType::Agent:
				case NpcType::Captain: return largerEnemyEnergy;
				default: return 0.f; // crates and the like
			}
		}

		uint32_t PassiveOf(const Player& player, uint8_t index) {
			const auto playerClass = player.GetCreatureClass(index);
			return playerClass ? playerClass->GetPassiveModifier() : 0;
		}
	}

	SquadOverdrive::SquadOverdrive(Instance& game) : mGame(game) {}

	void SquadOverdrive::Start(const PlayerPtr& player) {
		const auto hero = player ? player->GetDeployedCharacterObject() : nullptr;
		if (!hero || !player->GetOverdrive().CanStart()) {
			return;
		}
		player->ChangeOverdrive([](Overdrive& overdrive) { overdrive.Start(); });
		mGame.GetLua().Trace(std::format("OVERDRIVE started object={}", hero->GetId()));

		PassiveModifiers modifiers(mGame.GetLua());
		modifiers.Stop(hero);
		modifiers.Start(*hero, utils::hash_id("OverdriveModifier"));
		for (uint8_t index = 0; index < squadSize; ++index) {
			modifiers.Start(*hero, PassiveOf(*player, index));
		}
	}

	void SquadOverdrive::Update(const PlayerPtr& player, float seconds) {
		if (!player || !player->GetOverdrive().IsActive()) {
			return;
		}
		const auto hero = player->GetDeployedCharacterObject();
		const float duration = hero ? hero->GetAttributeValue(AttributeType::OverdriveDuration) : 0.f;

		bool ended = false;
		player->ChangeOverdrive([&](Overdrive& overdrive) { ended = overdrive.Drain(seconds, duration); });
		if (ended) {
			End(player);
		}
	}

	void SquadOverdrive::EnemyDied(const Object& enemy) {
		if (!enemy.HasCombatantData() || enemy.IsPlayerControlled() || IsHeroSummon(enemy)) {
			return;
		}
		const float energy = EnergyFor(enemy.GetNpcType());
		if (energy <= 0.f) {
			return;
		}
		for (const auto& [_, player] : mGame.GetPlayers()) {
			const auto hero = player->GetDeployedCharacterObject();
			if (!hero || hero->GetTeam() == enemy.GetTeam()) {
				continue;
			}
			const float buildup = hero->GetAttributeValue(AttributeType::OverdriveBuildup);
			player->ChangeOverdrive([&](Overdrive& overdrive) { overdrive.AddCharge(energy, buildup); });
		}
	}

	void SquadOverdrive::HeroGone(const PlayerPtr& player) {
		if (player && player->GetOverdrive().IsActive()) {
			player->ChangeOverdrive([](Overdrive& overdrive) { overdrive.Stop(); });
		}
	}

	void SquadOverdrive::End(const PlayerPtr& player) {
		const auto hero = player->GetDeployedCharacterObject();
		if (!hero) {
			return;
		}
		mGame.GetLua().Trace(std::format("OVERDRIVE ended object={}", hero->GetId()));

		// The OverdriveModifier's own script ends it once the player's Overdrive is over. How the
		// passives go back is not in the client: the borrowed ones end, and the hero's own starts
		// afresh, as it did on the way in.
		PassiveModifiers modifiers(mGame.GetLua());
		for (uint8_t index = 0; index < squadSize; ++index) {
			modifiers.Stop(*hero, PassiveOf(*player, index));
		}
		modifiers.Start(hero);
	}
}
