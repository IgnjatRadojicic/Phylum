
// Include
#include "damagesteal.h"

#include "combatevent.h"
#include "instance.h"
#include "magicnumbers.h"
#include "object.h"

// Game
namespace Game {
	DamageSteal::DamageSteal(Instance& game) : mGame(game) {}

	void DamageSteal::Apply(Object& attacker, const AttributesPtr& snapshot, float damage, Descriptors descriptors) {
		if (damage <= 0 || attacker.GetHealth() <= 0) {
			return;
		}
		const auto kind = utils::enum_wrapper { descriptors };
		const float counts = MagicNumbers::Game().LeechShare(kind.test(Descriptors::IsAoE), kind.test(Descriptors::IsBasic));
		const auto share = [&](AttributeType attribute) {
			return counts * (snapshot ? snapshot->GetValue(attribute) : attacker.GetAttributeValue(attribute));
		};

		if (const float health = damage * share(AttributeType::LifeSteal); health > 0) {
			const float before = attacker.GetHealth();
			const auto [amount, _] = attacker.Heal(nullptr, { health, health }, 0.f, Descriptors {}, false, true);
			mGame.SendCombatEvent(CombatEvent::Healed(attacker.GetId(), attacker.GetId(), amount, false, before, attacker.GetHealth()));
			mGame.ReportHeal(attacker.GetId(), attacker.GetId(), amount);
		}
		if (const float power = damage * share(AttributeType::ManaSteal); power > 0) {
			attacker.SetMana(attacker.GetMana() + power);
		}
	}
}
