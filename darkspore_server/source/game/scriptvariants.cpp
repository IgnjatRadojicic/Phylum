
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

		local values = {
			QuantumState = function(ability)
				eightRanks(ability, { "manaCost", "duration", "cooldown", "manaCoefficient", "slowDuration", "stunDuration", "banishDuration", "aoeDamage" })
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
