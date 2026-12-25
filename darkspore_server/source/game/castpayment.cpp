
// Include
#include "castpayment.h"

#include "config.h"
#include "instance.h"
#include "lua.h"
#include "object.h"

#include "utils/functions.h"

#include <format>

// Game
namespace Game {
	CastPayment::CastPayment(Object& caster, const Ability& ability, uint32_t abilityId, int32_t rank) :
		mCaster(caster), mAbilityId(abilityId)
	{
		CasterStats stats;
		stats.attributeValue = caster.GetAbilityAttributeValue(ability);
		stats.cooldownScale = caster.GetAttributeValue(AttributeType::CooldownScale);
		stats.attackSpeedScale = caster.GetAttributeValue(AttributeType::AttackSpeedScale);
		stats.overdrive = caster.IsOverdriveActive();

		CooldownRoll roll;
		roll.amount = utils::random::get<float>(0.f, 1.f);
		roll.direction = utils::random::get<float>(0.f, 1.f);

		mCost = AbilityCost::For(ability.GetCostData(caster.shared_from_this(), rank), stats, roll);
		if (Config::GetBool(ConfigKey::CONFIG_TEST_FREE_MANA)) {
			mCost.mana = 0;
		}
		if (caster.IsPlayerControlled() && caster.GetGame().GetCheats().castsAreFree) {
			mCost.mana = 0;
			mCost.cooldownMs = 0;
		}
	}

	const CastCost& CastPayment::GetCost() const {
		return mCost;
	}

	bool CastPayment::CanPay() const {
		return !mCaster.HasCooldown(mAbilityId) && mCaster.GetMana() >= mCost.mana;
	}

	CooldownSpan CastPayment::Pay(uint32_t castForMs) {
		if (mCost.mana > 0) {
			mCaster.SetMana(mCaster.GetMana() - mCost.mana);
		}

		const auto cooldownMs = mCost.cooldownMs > castForMs ? mCost.cooldownMs - castForMs : 0;
		mCaster.GetGame().GetLua().Trace(std::format("PAID ability={} object={} mana={:.0f} cooldown={}",
			mAbilityId, mCaster.GetId(), mCost.mana, cooldownMs));
		if (cooldownMs == 0) {
			return {};
		}
		return mCaster.GetCooldowns().Start(mAbilityId, mCaster.GetGame().GetTime(), cooldownMs);
	}
}
