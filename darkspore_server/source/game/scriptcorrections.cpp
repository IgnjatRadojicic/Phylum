
// Include
#include "scriptcorrections.h"

// Game
namespace Game {
	const char* const scriptCorrections = R"lua(
		ScriptCorrections = {}
		ScriptCorrections.IsUtility = 2 ^ 20 -- A mark of our own, on what is no ability of a hero

		local values = {
			-- Orcus' shield let nothing through at all in Apocalypse (hotfix of 17 June 2011: 90%).
			VerdanthBossDamageReductionModifier = function(shield)
				shield.damageReductionPercent[3] = 0.9
			end,

			-- Chrono Flux: its text says cooldowns get 33% shorter, but they are scaled to 33% (hotfix of 17 June 2011).
			LightspeedTempestSupport = function(ability)
				ability.cooldownScale = 1 - ability.cooldownScale
			end,

			-- Brutal Assault is a physical attack that was marked as energy (patch 5.3.0.109).
			BeastSmash = function(ability)
				if nBit.And(ability.descriptors, nDescriptors.IsEnergyDamage) ~= 0 then
					ability.descriptors = ability.descriptors - nDescriptors.IsEnergyDamage
				end
				ability.descriptors = nBit.Or(ability.descriptors, nDescriptors.IsPhysicalDamage)
			end,

			-- Proximity Mine was not marked as area damage (patch 5.3.0.109).
			ClaymoreTrapDetonate = function(ability)
				ability.descriptors = nBit.Or(ability.descriptors, nDescriptors.IsAoE)
			end,

			-- A second Soul Link was refused while the first one ran. It takes its place (patch 5.3.0.109).
			SoulLink = function(modifier)
				modifier.activationType = nActivationType.Unique
			end,

			-- What a control is was left out, so nothing that shortens or ends such a control knew it.
			PlasmaSentinelShock = function(modifier) modifier.debuffDescriptors = nDebuffDescriptors.IsShock end,
			StalkerShock = function(modifier) modifier.debuffDescriptors = nDebuffDescriptors.IsShock end,
			PlasmaRandom_WebbedLightning_ShockModifier = function(modifier) modifier.debuffDescriptors = nDebuffDescriptors.IsShock end,
			PsistormDebuff = function(modifier) modifier.debuffDescriptors = nDebuffDescriptors.IsSilence end,
			RocketSlow = function(modifier)
				modifier.descriptors = nDescriptors.IsDebuff
				modifier.debuffDescriptors = nDebuffDescriptors.IsSlow
			end,

			-- Seraph-XS's pipe bomb and the Citadel's discharge deal energy damage and did not say so.
			PipeBomb = function(ability)
				ability.descriptors = nBit.Or(ability.descriptors, nDescriptors.IsEnergyDamage, nDescriptors.IsAoE)
			end,
			CitadelDischarge = function(ability)
				ability.descriptors = nBit.Or(ability.descriptors, nDescriptors.IsEnergyDamage)
			end,

			-- Dancing is no ability of a hero (FireRavagerPassive below).
			DanceEmote = function(ability)
				ability.descriptors = nBit.Or(ability.descriptors or 0, ScriptCorrections.IsUtility)
			end
		}

		-- Three pick-ups name their animation and hold the hero for it, but do not play it. All other interactions do
		-- themselves. In the original it was seen (film of 1-1, 8:14), so EA's server played it.
		local function playsItsAnimation(ability)
			local takes = ability[2]
			ability[2] = function(...)
				nGameObject.SetAnimationState(nAbility.GetAgentID(), ability.animationstate)
				return takes(...)
			end
		end

		local functions = {
			PickUpQuestCrystal = playsItsAnimation,
			PickUpCrystal = playsItsAnimation,
			PickUpResurrectOrb = playsItsAnimation,

			-- An enemy that a Mutation Agent made an elite has a trait as all others have ("Swift" in the film of 2-1, 2:54,
			-- "Persistent" in that of 4-2, 4:10). The director gives them, and nothing in the script does.
			Elite_Transform_Modifier = function(modifier)
				local transform = modifier[nAbilityFns.Tick]
				modifier[nAbilityFns.Tick] = function(...)
					transform(...)
					nGameObject.GiveEliteTraits(nAbility.GetAgentID())
				end
			end,

			-- Fiery Eruption: only one enemy got the damage that comes "immediately". All get it who stand there then
			-- (hotfix of 17 June 2011).
			FireTempestSupport = function(ability)
				local onDamage = ability.OnDamage
				function ability.OnDamage(agent, target, snapshot, team, rank, cast)
					local now = nGameSimulator.GetGameTime()
					cast.eruptedAt = cast.eruptedAt or now
					cast.firstTime = cast.eruptedAt ~= now
					return onDamage(agent, target, snapshot, team, rank, cast)
				end
			end,

			-- Gravity Storm lifted even those whom nothing pushes or pulls (hotfix of 17 June 2011). In the arena it still does.
			GravityStormModifier = function(modifier)
				function modifier.CanUseModifier(target)
					return not (nAttribute.GetAttributeValue(target, nAttributeType.ImmuneToKnockback) > 0
						and nAttribute.GetAttributeValue(target, nAttributeType.ImmuneToPull) > 0 and nGameSimulator.IsChainGame())
				end
			end,

			-- Maldri's blow is weak one time in three. That made only its most damage smaller, not its least.
			QuantumStrike = function(ability)
				local getDamage = ability.GetDamage
				function ability.GetDamage(self)
					local damage = getDamage(self)
					if self.hitEffect == self.smallDamageEffect then
						damage[1] = damage[1] * self.smallDamageMultiplier
					end
					return damage
				end
			end,

			-- Viper's item makes his nova ready again in time with his shorter cooldowns. With 10% less it waited 10% of the time.
			LFPoisonRavager_Support_CooldownUpgradeModifier = function(modifier)
				modifier[nAbilityFns.Tick] = function()
					local less = nAttribute.GetAttributeValue(nAbility.GetAgentID(), nAttributeType.CooldownScale, nModifier_Overdrive.cooldownReduction)
					nThread.WaitForXSeconds(nAbility.GetRankedValue(modifier.duration) * (1 - less))
				end
			end,

			-- Krel's passive counts abilities. Picking something up, an obelisk and a dance counted as well.
			FireRavagerPassive = function(modifier)
				local handle = modifier[nAbilityFns.HandleEvent]
				modifier[nAbilityFns.HandleEvent] = function(event)
					local isUse = nAbility.GetAbilityEventType(event) == nAbilityEventFlags.UsedAbility
						and nBit.And(nAbility.GetAbilityEventIntData(event, 2), nBit.Or(nDescriptors.IsInteract, ScriptCorrections.IsUtility)) ~= 0
					return isUse or handle(event)
				end
			end,

			-- The light of Wraith's speed went out as soon as it was lit. It stays for as long as he is fast.
			Ghostform_MoveBuff_Modifier = function(modifier)
				modifier[nAbilityFns.Tick] = function()
					nThread.WaitForever()
				end
				modifier[nAbilityFns.Deactivate] = function()
					nGameObject.RemoveEffect(nModifier.GetMyAgentID(), modifier.modifierEffect)
				end
				modifier[nAbilityFns.HandleEvent] = function(event)
					if nAbility.GetAbilityEventType(event) == nAbilityEventFlags.StackModifier then
						if nModifier.IncrementStackCount() then
							modifier.moveSpeedBuffUpdate()
						end
						nModifier.ResetDuration()
					end
					return true
				end
			end,

			-- The passive of Nocturna's stealthy enemies has them seen again once hit, but never hid them.
			NocturnaBasicStealthPassive = function(modifier)
				modifier[nAbilityFns.Activate] = function()
					local agent = nModifier.GetMyAgentID()
					nGameObject.SetIsVisible(agent, false)
					nGameObject.SetStealthType(agent, nStealthTypes.Supernatural)
				end
				modifier[nAbilityFns.Deactivate] = function()
					local agent = nModifier.GetMyAgentID()
					nGameObject.SetIsVisible(agent, true)
					nGameObject.SetStealthType(agent, nStealthTypes.None)
				end
			end
		}

		function ScriptCorrections.OnRegister(name, script)
			if values[name] then
				values[name](script)
			end
		end

		function ScriptCorrections.OnLoaded()
			for name, correct in pairs(functions) do
				local script = nModifier.registered[nUtil.SPID(name)]
				if script then
					correct(script)
				end
			end
		end
	)lua";
}
