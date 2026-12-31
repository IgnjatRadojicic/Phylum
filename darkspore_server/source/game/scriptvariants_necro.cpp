
// Include
#include "scriptvariants.h"

// Game
namespace Game {
	const char* const scriptVariantsNecro = R"lua(
		local values, functions = ScriptVariants.values, ScriptVariants.functions
		local eightRanks, lastRanks, variantOf = ScriptVariants.eightRanks, ScriptVariants.lastRanks, ScriptVariants.variantOf
		local look, lastLooks = ScriptVariants.look, ScriptVariants.lastLooks

		-- Jinx, Curse of Weakness: rank 5 only makes enemies take more damage, rank 7 only makes them deal less.
		function values.VoodooTempestSupport(ability)
			eightRanks(ability, { "manaCost", "cooldown", "range", "manaCoefficient", "radius" })
		end
		function values.VoodooTempestWeaken(curse)
			eightRanks(curse, { "duration" })
			lastRanks(curse, "damageBuff", 0, 0, -0.5, -0.33)
			lastRanks(curse, "physicalDamageIncrease", 0.5, 0.25, 0, 0)
			lastRanks(curse, "energyDamageIncrease", 0.5, 0.25, 0, 0)
		end

		function functions.VoodooTempestSupport(ability)
			lastLooks(ability, "aoeEffect", "shadow_voodoo_curse_aoe_vulnerable", "shadow_voodoo_curse_weak_aoe")
		end

		-- Skar, Shadow Cloak: before he hides, rank 5 rids him of the last debuff and rank 7 frightens who stands near.
		function values.ShadowRavagerSupport(cloak)
			eightRanks(cloak, { "manaCost", "cooldown", "manaCoefficient" })
		end

		function values.Fear(fear) -- The game's own; enemies use the first three
			fear.duration = { 3, 4, 5, 5, 5, 5, 1, 0.5 }
		end

		function functions.ShadowRavagerSupport(cloak)
			local hide, fearRadius = cloak[nAbilityFns.Tick], 4
			local cleansed, frightens = look("shadow_ravager_stealth_cleanse_effect"), look("shadow_ravager_stealth_mod2_aoe_effect")

			cloak[nAbilityFns.Tick] = function()
				local rank, skar = nAbility.GetRank(), nAbility.GetAgentID()
				if rank == 5 or rank == 6 then
					local debuff = ScriptVariants.latest(skar, nDescriptors.IsDebuff)
					if debuff then
						nModifier.MarkForDelete(skar, debuff)
					end
					nEvent.Notify({ asset = cleansed, objectId = skar })
				elseif rank >= 7 then
					local x, y, z = nGameObject.GetPosition(skar)
					for _, enemy in ipairs(nObjectManager.GetObjectsInRadius(x, y, z, fearRadius, kType_Creature)) do
						if nGameObject.ValidateHostileTarget(nGameObject.GetTeam(skar), enemy) then
							nModifier.RequestModifier(enemy, skar, nUtil.SPID("Fear"), nAbility.GetAgentAttributeSnapshot(), rank)
						end
					end
					nEvent.Notify({ asset = frightens, position = { x, y, z } })
				end
				hide()
			end
		end

		-- Arakna, Essence Volley: rank 5 is one shot that explodes, farther for each soul. With rank 7 each shot takes the last buff of
		-- the one it hits.
		function values.SoulRavagerSupport(volley)
			eightRanks(volley, { "manaCost", "cooldown", "range", "manaCoefficient", "damage", "speed" })
			lastRanks(volley, "radius", 8, 8, 0, 0)
		end

		function functions.SoulRavagerSupport(volley)
			local fire, hit, leastRadius, mostSouls = volley[nAbilityFns.Tick], volley.hitTargetCallback, 4, 5
			local explodes = {} -- Bigger with each soul
			for souls = 0, mostSouls do
				explodes[souls] = look("shadow_soul_homing_bullet_impact_mod1_level" .. souls + 1 .. "_effect")
			end
			lastLooks(volley, "impactEvent", nil, "shadow_soul_homing_bullet_impact_mod2_buff_steal_effect")

			local function isBlast(rank)
				return rank == 5 or rank == 6
			end

			volley[nAbilityFns.Tick] = function()
				if not isBlast(nAbility.GetRank()) then
					return fire()
				end
				local arakna, own = nAbility.GetAgentID(), nThreadData.CreatePrivateTable()
				-- As in the game's script: the shot remembers the life steal, she keeps none.
				local steals = nAttribute.AddAttributeModifier(arakna, nAttributeType.LifeSteal, nAbility.GetRankedValue(volley.lifesteal))
				nAbility.RetakeAgentSnapshot()
				nAttribute.RemoveAttributeModifier(arakna, steals)
				local passive = nModifier.GetFirstModifierByGUID(arakna, nUtil.SPID("SoulRavagerPassive"))
				own.souls = passive ~= kObjIDNone and math.min(mostSouls, nModifier.CallFunctionInContext(passive, nModifier_SoulRavager_Passive.UseAllSouls) or 0) or 0
				own.shotsToFire = 1
				volley:tick(own)
			end

			volley.hasHitAreaCallback = true
			volley.hitAreaCallback = function(shot, _, _, rank, _, _, _, _, own)
				if isBlast(rank) then
					nEvent.Notify({ asset = explodes[own.souls], objectId = shot })
				end
				return false
			end

			volley.hitTargetCallback = function(shot, arakna, target, ability, a, b, c, rank, impact, own, ...)
				if isBlast(rank) then
					if nGameObject.GetObjectDistance(shot, target) > leastRadius + own.souls then
						return false
					end
				elseif rank >= 7 then
					local buff = ScriptVariants.latest(target, nDescriptors.IsBuff)
					if buff then
						nModifier.RequestModifier(arakna, target, nModifier.GetModifierGUID(buff), nModifier.GetInitiatorAttributeSnapshot(buff), nModifier.GetRank(buff))
						nModifier.MarkForDelete(target, buff)
					end
				end
				return hit(shot, arakna, target, ability, a, b, c, rank, impact, own, ...)
			end
		end
	)lua";
}
