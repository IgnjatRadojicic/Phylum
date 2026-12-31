
// Include
#include "scriptcorrections.h"

// Game
namespace Game {
	const char* const scriptCorrections = R"lua(
		ScriptCorrections = {}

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

			-- A second Soul Link was refused while the first one ran. It renews it (patch 5.3.0.109).
			SoulLink = function(modifier)
				modifier.activationType = nActivationType.UniqueResets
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

			-- Gravity Storm lifted even those whom nothing pushes or pulls (hotfix of 17 June 2011).
			GravityStormModifier = function(modifier)
				function modifier.CanUseModifier(target)
					return not (nAttribute.GetAttributeValue(target, nAttributeType.ImmuneToKnockback) > 0
						and nAttribute.GetAttributeValue(target, nAttributeType.ImmuneToPull) > 0)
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
