
// Include
#include "scriptvariants.h"

// Game
namespace Game {
	const char* const scriptVariantsPlasma = R"lua(
		local values, functions = ScriptVariants.values, ScriptVariants.functions
		local eightRanks, lastRanks, variantOf = ScriptVariants.eightRanks, ScriptVariants.lastRanks, ScriptVariants.variantOf
		local look, lastLooks = ScriptVariants.look, ScriptVariants.lastLooks

		-- Lumin, Chain Lightning: rank 5 stays with one enemy and shocks, rank 7 hurts less and leaves them open to energy.
		function values.LightningTempest_Support(bolt)
			eightRanks(bolt, { "manaCost", "range", "manaCoefficient" })
			lastRanks(bolt, "cooldown", 5, 5, 4, 4)
			lastRanks(bolt, "damage", { 10, 20 }, { 10, 20 }, { 5, 15 }, { 5, 15 })
		end

		function functions.LightningTempest_Support(bolt)
			local chain, openToEnergy = bolt.OnHitTarget, nUtil.SPID("ScopeDebuff")
			local shocking = { look("lightning_tempest_support_gear"), bolt.chainEffects[2] }
			local opening = { look("lightning_tempest_support_energy_vulnerable"), look("lightning_tempest_support_link_effect_energy_vulnerable") }

			local function hit(lumin, target, snapshot, _, step)
				local rank, share = nAbility.GetRank(), 1 + bolt.damageIncreasePerJump * step
				local damage = nAbility.GetRankedValue(bolt.damage)
				nGameObject.TakeDamage(snapshot, target, { damage[1] * share, damage[2] * share }, bolt.damageType, bolt.damageSource, bolt.damageCoefficient, bolt.descriptors)
				if rank < 7 then
					nModifier.RequestModifier(target, lumin, nUtil.SPID("ShockModifier"), snapshot, rank)
				else
					nModifier.RequestModifier(target, lumin, openToEnergy, snapshot, rank)
				end
			end

			bolt.OnHitTarget = function(target)
				local rank = nAbility.GetRank()
				if rank < 5 then
					return chain(target)
				end
				nTargetUtils.ChainHitTargets(nAbility.GetAgentID(), target, nAbility.GetRankedValue(bolt.chainLeapRadius), rank < 7 and 0 or bolt.maxChains, bolt.hitEffect,
					rank < 7 and shocking or opening, bolt.timeToNextJump, hit, nil, nAbility.GetAgentAttributeSnapshot(), true)
				return false
			end
		end

		function values.ScopeDebuff(open) -- The game's own; enemies use the first three
			open.duration = { 8, 10, 12, 12, 12, 12, 3, 3 }
			open.percentDamageDebuff = { 0.5, 0.75, 1, 1, 1, 1, 0.2, 0.2 }
			open.maxStackCount = { 1, 1, 1, 1, 1, 1, 1, 1 }
		end

		function values.ShockModifier(shock) -- The game's own, with the times Lumin's needs already
			eightRanks(shock, { "duration" })
		end

		-- Zrin, Plasma Column: with rank 5 the pets have one as well, with rank 7 it burns twice as often and half as much each time.
		function values.PlasmaSentinelSupport(column)
			eightRanks(column, { "manaCost", "cooldown", "manaCoefficient", "radius" })
			lastRanks(column, "duration", 6, 6, 8, 8)
			lastRanks(column, "damage", { 1.5, 1.5 }, { 1.5, 1.5 }, { 1.5, 1.5 }, { 1.5, 1.5 })
			lastRanks(column, "damageRepeatInterval", 0.5, 0.5, 0.25, 0.25)
		end

		function functions.PlasmaSentinelSupport(column)
			lastLooks(column, "columnEffect", nil, "el_plasmasentinel_support_mod_loot2x")
			local light = column.TimeToHitAction

			-- Longer with the pet's own bonus for areas, and never wider
			local function burnAround(pet, snapshot, damage, radius, interval, seconds)
				local left = seconds * (1 + nAttribute.GetAttributeValue(pet, nAttributeType.AoEDurationIncrease))
				nGameObject.AddEffect(pet, column.columnEffect)
				repeat
					local x, y, z = nGameObject.GetPosition(pet)
					for _, enemy in ipairs(nObjectManager.GetObjectsInRadius(x, y, z, radius, nSporeLabs.damageableObjectTypes)) do
						if enemy ~= pet and nGameObject.ValidateHostileTarget(nGameObject.GetTeam(pet), enemy) then
							nGameObject.TakeDamage(snapshot, enemy, damage, column.damageType, column.damageSource, column.damageCoefficient, column.descriptors)
						end
					end
					nThread.WaitForXSeconds(interval, snapshot)
					left = left - interval
				until left <= interval or not nGameObject.IsAlive(pet)
				if nObjectManager.IsValidObject(pet) then
					nGameObject.RemoveEffect(pet, column.columnEffect)
				end
			end

			column.TimeToHitAction = function(...)
				local rank = nAbility.GetRank()
				if rank == 5 or rank == 6 then
					for _, pet in ipairs(nObjectManager.GetObjectsOfOwner(nAbility.GetAgentID())) do
						if nGameObject.GetType(pet) == kType_Creature and nGameObject.IsAlive(pet) then
							nThread.CreateThreadForObject(pet, burnAround, pet, nAbility.GetAgentAttributeSnapshot(), nAbility.GetRankedValue(column.damage),
								nAbility.GetRankedValue(column.radius), nAbility.GetRankedValue(column.damageRepeatInterval), nAbility.GetRankedValue(column.duration))
						end
					end
				end
				return light(...)
			end
		end

		-- Char, Fiery Eruption: rank 5 is of rock and physical, rank 7 sets on fire who stands in the first blast, and is over then.
		function values.FireTempestSupport(eruption)
			for rank = 7, 8 do
				eruption.damagepertick[rank] = { 0, 0 }
				eruption.numticks[rank] = 1
			end
		end

		-- Krel's burn, one from each hero: once a second in place of twice
		function functions.FireRavagerBurn(burn)
			burn.duration = { 4, 4, 4, 4, 4, 4, 4, 4 }
			burn.tickDuration = { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 1, 1 }
			burn.tickDamage = { { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 }, { 4, 4 }, { 4, 4 } }
		end

		function functions.FireTempestSupport(eruption)
			local tick, erupt, burn = eruption[nAbilityFns.Tick], eruption.OnDamage, nUtil.SPID("FireRavagerBurn")

			-- What the first blast does with these ranks. True when it is that one and it hurt.
			local function firstBlast(ability, target, snapshot, rank, cast)
				local now = nGameSimulator.GetGameTime()
				cast.eruptedAt = cast.eruptedAt or now
				return cast.eruptedAt == now and nGameObject.TakeDamage(snapshot, target, GetRankedValueHelper(ability.damage, rank), ability.damageType, ability.damageSource,
					ability.damageCoefficient, ability.descriptors)
			end

			local function healLess(ability, char, target, snapshot, team, rank)
				if nGameObject.ValidateHostileTarget(team, target) then
					nModifier.RequestModifier(target, char, GetRankedValueHelper(ability.modifiers, rank), snapshot, rank)
				end
			end

			for rank = 5, 6 do
				eruption.effectObject[rank] = nUtil.GetAsset("FireTempestSupport_Rocks.Noun")
			end
			local rocks = variantOf(eruption, {
				damageSource = nDamageSources.Physical,
				descriptors = eruption.descriptors - nDescriptors.IsEnergyDamage + nDescriptors.IsPhysicalDamage
			})
			function rocks.OnDamage(char, target, snapshot, team, rank, cast)
				firstBlast(rocks, target, snapshot, rank, cast)
				healLess(rocks, char, target, snapshot, team, rank)
			end

			eruption.OnDamage = function(char, target, snapshot, team, rank, cast)
				if rank < 7 then
					return erupt(char, target, snapshot, team, rank, cast)
				end
				if firstBlast(eruption, target, snapshot, rank, cast) then
					nModifier.RequestModifier(target, char, burn, snapshot, rank)
				end
				healLess(eruption, char, target, snapshot, team, rank)
			end

			eruption[nAbilityFns.Tick] = function()
				local rank = nAbility.GetRank()
				if rank ~= 5 and rank ~= 6 then
					return tick()
				end
				rocks:tick()
				nThread.WaitForXSeconds(2)
			end
		end
	)lua";
}
