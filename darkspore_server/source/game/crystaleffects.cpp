
// Include
#include "crystaleffects.h"
#include "abilityevent.h"
#include "catalyst.h"
#include "crystalgrid.h"
#include "instance.h"
#include "modifiersystem.h"
#include "noun.h"
#include "object.h"
#include "player.h"

// Game
namespace Game {
	CrystalEffects::CrystalEffects(Instance& game) : mGame(game) {}

	void CrystalEffects::Refresh(const Player& player) {
		constexpr float bonusPerLine = 0.5f; // threeInARowBonusPercent of CrystalTuning

		// Between the end of the old effects and the start of the new ones the maxima are lower.
		const auto hero = player.GetDeployedCharacterObject();
		const float health = hero ? hero->GetHealth() : 0.f;
		const float mana = hero ? hero->GetMana() : 0.f;

		auto& modifiers = mGame.GetModifiers();
		auto& running = mModifiers[player.GetId()];
		for (const auto id : running) {
			modifiers.End(id);
		}
		running.clear();

		if (!hero || hero->IsDead()) {
			return;
		}
		const auto linesOf = CrystalGrid::CountLines(player.GetCatalystLines());
		for (uint32_t slot = 0; slot < CrystalGrid::slots; ++slot) {
			const auto catalyst = player.GetCatalyst(slot);
			const auto noun = catalyst ? NounDatabase::Instance().Get(catalyst.GetNounId()) : nullptr;
			if (!noun || noun->GetCrystalModifier() == 0) {
				continue;
			}
			// A crystal's level is its modifier's rank.
			const auto id = modifiers.RequestByGuid(noun->GetCrystalModifier(), hero->GetId(), {}, catalyst.GetLevel());
			if (id == 0) {
				continue;
			}
			running.push_back(id);
			if (linesOf[slot] > 0) {
				AbilityEvent bonus(AbilityEventType::CrystalBonus);
				bonus.SetGUID(1, id).SetFloat(2, static_cast<float>(linesOf[slot]) * bonusPerLine);
				mGame.SendAbilityEvent(hero->GetId(), bonus);
			}
		}
		hero->SetHealth(health);
		hero->SetMana(mana);
	}
}
