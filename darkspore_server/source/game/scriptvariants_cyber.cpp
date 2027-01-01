
// Include
#include "scriptvariants.h"

// Game
namespace Game {
	const char* const scriptVariantsCyber = R"lua(
		local values, functions = ScriptVariants.values, ScriptVariants.functions
		local eightRanks, lastRanks, variantOf = ScriptVariants.eightRanks, ScriptVariants.lastRanks, ScriptVariants.variantOf
		local look, lastLooks = ScriptVariants.look, ScriptVariants.lastLooks

		-- Goliath, Arc Weld: rank 5 leaps farther, rank 7 leaps from the first enemy to five others at once.
		function values.EnergySentinelActive(weld)
			eightRanks(weld, { "manaCost", "cooldown", "range", "manaCoefficient", "hitArcLength" })
			lastRanks(weld, "chainLeapRadius", 12, 15, 7, 10)
		end

		function functions.EnergySentinelActive(weld)
			local chain, webs = weld.OnHitTarget, 5

			local function arc(from, to, snapshot, step)
				nEvent.Notify({ asset = weld.hitEffect, objectId = to })
				nEvent.Notify({ asset = weld.chainEffects[step + 1], objectId = from, secondaryObjectId = to })
				weld.OnChainHit(nAbility.GetAgentID(), to, snapshot, nil, step)
			end

			weld.OnHitTarget = function(target)
				if nAbility.GetRank() < 7 then
					return chain(target)
				end
				local goliath, snapshot = nAbility.GetAgentID(), nAbility.GetAgentAttributeSnapshot()
				local team = nGameObject.GetTeam(goliath)
				nThread.WaitForXSeconds(weld.timeToNextJump, snapshot)
				local x, y, z = nGameObject.GetPosition(target)
				local near = nObjectManager.GetObjectsInRadius(x, y, z, nAbility.GetRankedValue(weld.chainLeapRadius), kType_Creature)
				arc(goliath, target, snapshot, 0)
				nThread.WaitForXSeconds(weld.timeToNextJump, snapshot)

				-- One after the other from any place on the list, until all have hit. With few enemies some are hit more than once. An
				-- arc that would come to the first one again makes place for another. That is what the game's script is for, but it
				-- raises the end of a loop that has begun, which Lua does not notice, so there it is lost.
				local place, left = #near > 1 and math.random(#near) or 1, webs
				for _ = 1, webs * #near do
					place = place + 1
					for offset = 1, #near do
						local other = near[(place + offset - 1) % #near + 1]
						if other == target then
							break
						elseif other ~= goliath and nGameObject.ValidateHostileTarget(team, other) then
							arc(target, other, snapshot, 1)
							left = left - 1
							break
						end
					end
					if left == 0 then
						break
					end
				end
				return false
			end
		end

		-- Meditron, Reconstruct: rank 5 rids the friend of all debuffs at the end, rank 7 has them take a quarter less damage
		-- meanwhile. Neither gives more health.
		function values.FieldMedicSupport(heal)
			eightRanks(heal, { "manaCost", "cooldown", "manaCoefficient", "tickHealing" })
		end

		function values.FieldMedicHealthBuff(buff)
			lastRanks(buff, "duration", 1, 1, 5, 5)
		end

		function functions.FieldMedicHealthBuff(buff)
			local giveHealth, lessDamage = buff[nAbilityFns.Tick], 0.25
			buff[nAbilityFns.Tick] = function()
				local rank = nAbility.GetRank()
				if rank < 5 then
					return giveHealth()
				end
				if rank >= 7 then
					nAttribute.AddAttributeModifier(nAbility.GetAgentID(), nAttributeType.DamageReduction, lessDamage)
				end
				nThread.WaitForever()
			end
		end

		function functions.FieldMedicSupport(heal)
			local channel, cleansed = heal[nAbilityFns.Tick], look("effect_fieldmedicsupport_target_cleanse")
			lastLooks(heal, "hitEffect", nil, "effect_fieldmedicsupport_target_defend")
			lastLooks(heal, "hitSelfEffect", nil, "effect_fieldmedicsupport_target_defend")
			heal[nAbilityFns.Tick] = function()
				channel()
				local own, rank = nThreadData.GetPrivateTable(), nAbility.GetRank()
				local friend = own and own.target
				if (rank == 5 or rank == 6) and friend and nObjectManager.IsValidObject(friend) then
					for _, debuff in ipairs(nModifier.GetModifiersMatchingDescriptor(friend, nDescriptors.IsDebuff)) do
						nModifier.MarkForDelete(friend, debuff)
					end
					nEvent.Notify({ asset = cleansed, objectId = friend })
				end
			end
		end

		-- Seraph-XS, Auto Turret: rank 5 fires a beam that stays on its enemy, rank 7 missiles that find theirs. The turret looks the
		-- same and stays what it was placed as.
		function values.TurretTrap(place)
			eightRanks(place, { "manaCost", "cooldown", "range", "manaCoefficient" })
		end

		local placing, placed = {}, {} -- The rank of each Seraph's last turret, and of each turret

		function functions.TurretTrap(place)
			local build = place[nAbilityFns.Tick]
			place[nAbilityFns.Tick] = function()
				placing[nAbility.GetAgentID()] = nAbility.GetRank()
				build()
			end
		end

		function functions.TurretLaser(laser)
			local shoot, stop = laser[nAbilityFns.Tick], laser[nAbilityFns.Deactivate]

			local beam = variantOf(laser, {
				timetorelease = 60, tickTime = 1, reach = 10,
				hitEffect = kInvalidGUID, targetEffect = laser.hitEffect
			})
			function beam.OnTick(turret, target, snapshot) -- True ends it
				if not nGameObject.ValidateHostileTarget(nGameObject.GetTeam(turret), target) or nGameObject.GetObjectDistance(turret, target) > beam.reach then
					return true
				end
				nGameObject.TakeDamage(snapshot, target, nAbility.GetRankedValue(laser.damage), laser.damageType, laser.damageSource, laser.damageCoefficient, laser.descriptors)
				return not nGameObject.IsAlive(target)
			end

			local missile = nAbility_Projectile_Template:new()
			for name, value in pairs({
				descriptors = nBit.Or(nDescriptors.IsProjectile, nDescriptors.IsEnergyDamage, nDescriptors.IsAoE),
				range = { 35, 35 }, damage = laser.damage, damageType = laser.damageType, damageSource = laser.damageSource, damageCoefficient = laser.damageCoefficient,
				distance = 25, speed = { 10, 10 }, homing = { true, true }, radius = { 0, 0 }, timetohit = { 0.2 }, timetorelease = 0.5,
				animationstate = laser.animationstate, object = nUtil.GetAsset("Ability_HomingProjectile.Noun"),
				trail = nUtil.GetAsset("cyber_missile_homing_projectile.ServerEventDef"), onHitEvent = nUtil.GetAsset("cyber_missile_homing_hit.ServerEventDef")
			}) do
				missile[name] = value
			end

			local function kindOf(turret)
				placed[turret] = placed[turret] or placing[nGameObject.GetOwnerID(turret)] or 1
				local rank = placed[turret]
				return rank >= 7 and missile or rank >= 5 and beam or nil
			end

			local shining = {} -- The turrets whose beam is on

			function laser.rangeOf(turret)
				if shining[turret] then
					return -1 -- Nothing. An attack would begin anew after its cooldown, beside the one that still runs
				end
				return kindOf(turret) == missile and missile.range[1] or nil -- It notices enemies within 12
			end

			laser[nAbilityFns.Tick] = function()
				local turret = nAbility.GetAgentID()
				local kind = kindOf(turret)
				if kind then
					shining[turret] = kind == beam or nil
					kind:tick()
				else
					shoot()
				end
			end
			laser[nAbilityFns.Deactivate] = function()
				local turret = nAbility.GetAgentID()
				local kind = kindOf(turret)
				shining[turret] = nil
				if kind then
					kind:deactivate()
				else
					stop()
				end
			end
		end
	)lua";
}
