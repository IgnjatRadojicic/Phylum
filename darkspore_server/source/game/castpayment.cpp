
// Include
#include "castpayment.h"

#include "config.h"
#include "instance.h"
#include "lua.h"
#include "object.h"

#include "utils/functions.h"

#include <algorithm>
#include <format>

// Game
namespace Game {
	namespace {
		// 0x9dd6f0: the first is in the client's code, the second in LabsTuning (0x85f15b0c).
		constexpr uint32_t sharedCooldownMs = 500;
		constexpr uint32_t sharedCooldownInArenaMs = 1000;
	}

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
		const bool isFree = caster.IsPlayerControlled() && caster.GetGame().GetCheats().castsAreFree;
		if (isFree) {
			mCost.mana = 0;
			mCost.cooldownMs = 0;
		}

		// EA has enemies wait too. Ours do not yet: it changes how hard they are.
		mStartsShared = caster.IsPlayerControlled() && !isFree && ability.HasGlobalCooldown();
		mWaitsForShared = mStartsShared && !utils::enum_wrapper { ability.GetDescriptors() }.test(Descriptors::IsBasic);
	}

	const CastCost& CastPayment::GetCost() const {
		return mCost;
	}

	bool CastPayment::CanPay() const {
		return GetCooldownLeft() == 0 && mCaster.GetMana() >= mCost.mana;
	}

	uint32_t CastPayment::GetCooldownLeft() const {
		const auto shared = mWaitsForShared ? mCaster.GetCooldowns().SharedLeft(mCaster.GetGame().GetTime()) : 0;
		return std::max(mCaster.GetCooldownLeft(mAbilityId), shared);
	}

	CooldownSpan CastPayment::Pay(uint32_t castForMs) {
		if (mCost.mana > 0) {
			mCaster.SetMana(mCaster.GetMana() - mCost.mana);
		}

		if (mStartsShared) {
			const auto now = mCaster.GetGame().GetTime();
			mCaster.GetCooldowns().StartShared(now - std::min<uint64_t>(now, castForMs),
				mCaster.GetGame().GetArena() ? sharedCooldownInArenaMs : sharedCooldownMs);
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
