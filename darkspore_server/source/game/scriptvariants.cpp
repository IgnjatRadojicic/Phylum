
// Include
#include "scriptvariants.h"

// Game
namespace Game {
	const char* const scriptVariants = R"lua(
		ScriptVariants = {}

		-- The scripts have pairs of values, the second for the arena it seems (stuns take half as long). Ranks above 2 would all read it.
		local function eightRanks(script, names)
			for _, name in ipairs(names) do
				local pair = script[name]
				if type(pair) == "table" and #pair == 2 then
					script[name] = { pair[1], pair[2], pair[1], pair[2], pair[1], pair[2], pair[1], pair[2] }
				end
			end
		end

		-- The values of ranks 5 to 8, behind the first four
		local function lastRanks(script, name, five, six, seven, eight)
			local pair = script[name]
			script[name] = { pair[1], pair[2], pair[1], pair[2], five, six, seven, eight }
		end

		local values = {
			-- Maldri
			QuantumState = function(ability)
				eightRanks(ability, { "manaCost", "duration", "cooldown", "manaCoefficient", "slowDuration", "stunDuration", "banishDuration", "aoeDamage" })
			end,

			-- Jinx: rank 5 only makes enemies take more damage, rank 7 only makes them deal less.
			VoodooTempestSupport = function(ability)
				eightRanks(ability, { "manaCost", "cooldown", "range", "manaCoefficient", "radius" })
			end,
			VoodooTempestWeaken = function(curse)
				eightRanks(curse, { "duration" })
				lastRanks(curse, "damageBuff", 0, 0, -0.5, -0.33)
				lastRanks(curse, "physicalDamageIncrease", 0.5, 0.25, 0, 0)
				lastRanks(curse, "energyDamageIncrease", 0.5, 0.25, 0, 0)
			end,

			-- Arborus: rank 5 gives health and no damage, rank 7 more damage at once and fewer times.
			ArborealMight = function(ability)
				eightRanks(ability, { "manaCost", "cooldown", "manaCoefficient" })
			end,
			ArborealMightModifier = function(might)
				eightRanks(might, { "duration", "damagePercentReduction", "nearbyDeathDistance" })
				lastRanks(might, "maxStackCount", 5, 2, 3, 1)
				lastRanks(might, "damagePercentBuff", 0, 0, 0.15, 0.33)
				might.healthPercentBuff = { 0, 0, 0, 0, 0.05, 0.1, 0, 0 }
			end,

			-- Orion
			LightspeedTempestSupport = function(ability)
				eightRanks(ability, { "manaCost", "cooldown", "range", "manaCoefficient", "speed" })
			end
		}

		-- Probability Assault (Maldri)
		local assault = { range = 5, nearest = 5, farthest = 15, criticalEffects = 3 }

		-- Rank 5: enemies around him stand somewhere else once it is over.
		function assault.ThrowAround(maldri)
			local x, y, z = nGameObject.GetPosition(maldri)
			local team = nGameObject.GetTeam(maldri)
			for _, enemy in ipairs(nObjectManager.GetObjectsInRadius(x, y, z, assault.range, kType_Creature)) do
				if nGameObject.IsAlive(enemy) and nGameObject.ValidateHostileTarget(team, enemy) then
					local found, toX, toY, toZ = GetRandomJumpPositionInRange(maldri, assault.nearest, assault.farthest)
					if found then
						nLocomotion.TeleportObject(enemy, toX, toY, toZ)
						nEvent.Notify({ asset = nAbility_QuantumState.aoeImpactEffect, objectId = enemy })
					end
				end
			end
		end

		-- Rank 7: a critical hit sets off three different effects, any other hit one.
		function assault.Strike(target, isCritical)
			local effects = { DoSlowEffect, DoStunEffect, DoKnockbackEffect, DoAOEEffect, DoBanishEffect }
			for _ = 1, isCritical and assault.criticalEffects or 1 do
				table.remove(effects, math.random(#effects))(target)
			end
		end

		local functions = {
			QuantumStateModifier = function(modifier)
				local tick, stop, handle = modifier[nAbilityFns.Tick], modifier[nAbilityFns.Deactivate], modifier[nAbilityFns.HandleEvent]

				modifier[nAbilityFns.Deactivate] = function()
					stop()
					local rank = nAbility.GetRank()
					if rank == 5 or rank == 6 then
						assault.ThrowAround(nAbility.GetAgentID())
					end
				end

				-- The game's own handler takes a hit only now and then. The one it took is the one whose time it noted.
				modifier[nAbilityFns.HandleEvent] = function(event)
					local own = nThreadData.GetPrivateTable()
					local before = own.attackTime
					local goesOn = handle(event)
					if own.attackTime ~= before then
						own.isCritical = nAbility.GetAbilityEventType(event) == nAbilityEventFlags.DealtDamage and nAbility.GetAbilityEventGUIDData(event, 8) ~= 0
					end
					return goesOn
				end

				modifier[nAbilityFns.Tick] = function()
					local rank = nAbility.GetRank()
					if rank ~= 7 and rank ~= 8 then
						return tick()
					end
					local own, team = nThreadData.GetPrivateTable(), nGameObject.GetTeam(nModifier.GetMyAgentID())
					while true do
						local target = own.debuffTarget
						if target then
							if nGameObject.ValidateHostileTarget(team, target) then
								own.applyingDebuff = true
								assault.Strike(target, own.isCritical)
								own.applyingDebuff = false
							end
							own.debuffTarget = nil
						end
						coroutine.yield()
					end
				end
			end,

			-- Arboreal Might: the health of rank 5 grows with each stack, as the damage does.
			ArborealMightModifier = function(might)
				local start, handle = might[nAbilityFns.Activate], might[nAbilityFns.HandleEvent]
				local function giveHealth(stacks)
					local own, agent = nThreadData.GetPrivateTable(), nAbility.GetAgentID()
					local share = nAbility.GetRankedValue(might.healthPercentBuff)
					if share > 0 and own.healthStacks ~= stacks then
						if own.healthMod then
							nAttribute.RemoveAttributeModifier(agent, own.healthMod)
						end
						own.healthMod = nAttribute.AddAttributeModifier(agent, nAttributeType.MaxHealth, share * stacks, nAttributeOp.kPercentChange)
						own.healthStacks = stacks
					end
				end

				might[nAbilityFns.Activate] = function()
					start()
					giveHealth(1)
				end
				might[nAbilityFns.HandleEvent] = function(event)
					local goesOn = handle(event)
					if nAbility.GetAbilityEventType(event) == nAbilityEventFlags.StackModifier then
						giveHealth(nModifier.GetMyStackCount())
					end
					return goesOn
				end
			end,

			-- Chrono Flux (Orion): in place of shorter cooldowns, rank 5 takes the target's buffs and gives each to Orion once, at its
			-- highest rank. Rank 7 makes the friends around the target faster.
			LightspeedTempestSupport = function(ability)
				local shorten, haste = ability.hitTargetCallback, nUtil.SPID("LightSpeedHaste")

				local function steal(orion, target)
					local best = {}
					for _, buff in ipairs(nModifier.GetModifiersMatchingDescriptor(target, nDescriptors.IsBuff)) do
						local guid, rank = nModifier.GetModifierGUID(buff), nModifier.GetRank(buff)
						if not best[guid] or rank > best[guid] then
							best[guid] = rank
							nModifier.RequestModifier(orion, orion, guid, nModifier.GetInitiatorAttributeSnapshot(buff), rank)
						end
						nModifier.MarkForDelete(target, buff)
					end
				end

				local function hasten(orion, shot, rank)
					local x, y, z = nGameObject.GetPosition(shot)
					local radius = GetRankedValueHelper(ability.cooldownResetRadius, rank) * (1 + nAttribute.GetAttributeValue(orion, nAttributeType.AoERadius))
					local team, snapshot = nGameObject.GetTeam(shot), nGameObject.GetAttributeSnapshot(shot)
					for _, friend in ipairs(nObjectManager.GetObjectsInRadius(x, y, z, radius)) do
						if nSporeLabs.CanBeDamaged(friend) and nGameObject.ValidateFriendlyTarget(team, friend) then
							nModifier.RequestModifier(friend, orion, haste, snapshot, rank)
						end
					end
				end

				ability.hitTargetCallback = function(shot, orion, target, a, b, c, d, rank, ...)
					if rank < 5 then
						return shorten(shot, orion, target, a, b, c, d, rank, ...)
					end
					if not nGameObject.IsAlive(target) then
						return false
					end
					if nGameObject.GetType(target) == kType_Creature and nGameObject.ValidateHostileTarget(nGameObject.GetTeam(shot), target) then
						nAbility_Projectile_Template.StandardDamage(shot, orion, target, a, b, c, d, rank, ...)
					end
					if rank < 7 then
						steal(orion, target)
					else
						hasten(orion, shot, rank)
					end
					return true
				end
			end
		}

		function ScriptVariants.OnRegister(name, script)
			if values[name] then
				values[name](script)
			end
		end

		function ScriptVariants.OnLoaded()
			for name, add in pairs(functions) do
				local script = nModifier.registered[nUtil.SPID(name)]
				if script then
					add(script)
				end
			end
		end
	)lua";
}
