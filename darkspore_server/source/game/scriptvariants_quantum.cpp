
// Include
#include "scriptvariants.h"

// Game
namespace Game {
	const char* const scriptVariantsQuantum = R"lua(
		local values, functions = ScriptVariants.values, ScriptVariants.functions
		local eightRanks, lastRanks, variantOf = ScriptVariants.eightRanks, ScriptVariants.lastRanks, ScriptVariants.variantOf
		local look, lastLooks = ScriptVariants.look, ScriptVariants.lastLooks

		-- Maldri, Probability Assault
		function values.QuantumState(ability)
			eightRanks(ability, { "manaCost", "duration", "cooldown", "manaCoefficient", "slowDuration", "stunDuration", "banishDuration", "aoeDamage" })
		end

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

		function functions.QuantumStateModifier(modifier)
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

		-- Orion, Chrono Flux: in place of shorter cooldowns, rank 5 takes the target's buffs and gives each to Orion once, at its
		-- highest rank. Rank 7 makes the friends around the target faster.
		function values.LightspeedTempestSupport(ability)
			eightRanks(ability, { "manaCost", "cooldown", "range", "manaCoefficient", "speed" })
		end

		function functions.LightspeedTempestSupport(ability)
			local shorten, haste = ability.hitTargetCallback, nUtil.SPID("LightSpeedHaste")
			lastLooks(ability, "impactEvent", "spacetime_lightspeed_banish_cleanse", "spacetime_lightspeed_banish_haste")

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
				if not (nGameObject.IsAlive(target) and nGameObject.GetType(target) == kType_Creature
					and nGameObject.ValidateHostileTarget(nGameObject.GetTeam(shot), target)) then
					return false
				end
				nAbility_Projectile_Template.StandardDamage(shot, orion, target, a, b, c, d, rank, ...)
				if rank < 7 then
					steal(orion, target)
				else
					hasten(orion, shot, rank)
				end
				return true
			end
		end

		-- Vex, Chrono Blink: rank 5 hurts more and only interrupts, after rank 7 he is back where he came from.
		function values.TimeRavagerSupport(blink)
			eightRanks(blink, { "manaCost", "cooldown", "range", "manaCoefficient", "radius" })
			lastRanks(blink, "damage", { 12, 18 }, { 12, 18 }, { 8, 14 }, { 8, 14 })
		end

		function values.TimeRavagerSupportModifier(stop)
			lastRanks(stop, "duration", 0.25, 0.25, 3, 1)
		end

		function functions.TimeRavagerSupport(blink)
			local once, timeBeforeTheWayBack = blink[nAbilityFns.Tick], 0.075
			lastLooks(blink, "wormholeExitFX_2", "wormhole_exit_effect_damageMod")

			local function openWormhole(fromX, fromY, fromZ, toX, toY, toZ)
				local facing = { nVector.direction(toX, toY, toZ, fromX, fromY, fromZ) }
				nEvent.Notify({ asset = blink.wormholeEntranceFX, position = { fromX, fromY, fromZ }, facing = facing })
				nEvent.Notify({ asset = blink.wormholeExitFX, position = { toX, toY, toZ } })
			end

			local function stepOut(vex, found, x, y, z, turns)
				if not found then
					found, x, y, z = nLocomotion.FindBallRollPosition(vex, x, y, z)
				end
				if found then
					nEvent.Notify({ asset = blink.wormholeExitFX_2, position = { x, y, z } })
					nLocomotion.TeleportObject(vex, x, y, z, turns)
				end
				return found, x, y, z
			end

			local function strike(vex, team, snapshot, x, y, z)
				for _, object in ipairs(nObjectManager.GetObjectsInRadius(x, y, z, nAbility.GetRankedValue(blink.radius))) do
					local kind = nGameObject.GetType(object)
					local isStopped = kind == kType_Projectile and nGameObject.GetTeam(object) ~= team
					if kind == kType_Creature and nGameObject.ValidateHostileTarget(team, object) then
						isStopped = nGameObject.TakeDamage(snapshot, object, nAbility.GetRankedValue(blink.damage), blink.damageType, blink.damageSource, blink.damageCoefficient, blink.descriptors)
					end
					if isStopped then
						nModifier.RequestModifier(object, vex, blink.modifier, snapshot, nAbility.GetRank())
					end
				end
			end

			blink[nAbilityFns.Tick] = function()
				if nAbility.GetRank() < 7 then
					return once()
				end
				local vex, target, snapshot = nAbility.GetAgentID(), nAbility.GetTargetID(), nAbility.GetAgentAttributeSnapshot()
				local team = nGameObject.GetTeam(vex)
				local isAtEnemy = nGameObject.ValidateHostileTarget(team, target)
				nAbility.SendAbilityEvent(nAbility.CreateAbilityEvent(nAbilityEventFlags.BreakRoot), vex)

				local homeX, homeY, homeZ = nGameObject.GetPosition(vex)
				openWormhole(homeX, homeY, homeZ, nAbility.GetTargetPosition())
				nGameObject.SetAnimationState(vex, blink.animationstate)
				nThread.WaitForXSeconds(blink.blinkintime, snapshot)

				local found, x, y, z
				if isAtEnemy then
					found, x, y, z = nLocomotion.FindGoodMeleePosition(vex, target)
					if not found then
						x, y, z = nGameObject.GetPosition(target)
					end
				else
					x, y, z = nAbility.GetTargetPosition()
					found = nLocomotion.IsPositionReachable(vex, x, y, z)
				end
				found, x, y, z = stepOut(vex, found, x, y, z, not isAtEnemy)
				if not found then
					return
				end
				nGameObject.SetAnimationState(vex, blink.outanimationstate)
				nThread.WaitForXSeconds(blink.timetohit, snapshot)
				strike(vex, team, snapshot, x, y, z)

				nThread.WaitForXSeconds(timeBeforeTheWayBack, snapshot)
				openWormhole(x, y, z, homeX, homeY, homeZ)
				nThread.WaitForXSeconds(blink.blinkintime, snapshot)
				if stepOut(vex, nLocomotion.IsPositionReachable(vex, homeX, homeY, homeZ), homeX, homeY, homeZ, not isAtEnemy) then
					nThread.WaitForXSeconds(blink.blinkouttime, snapshot)
				end
			end
		end
	)lua";
}
