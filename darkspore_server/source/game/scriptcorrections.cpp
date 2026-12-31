
// Include
#include "scriptcorrections.h"

// Game
namespace Game {
	const char* const scriptCorrections = R"lua(
		ScriptCorrections = {}
		ScriptCorrections.IsUtility = 2 ^ 20 -- A mark of our own, on what is no ability of a hero

		-- Runs a function of the game's with some of what it looks up replaced, for it alone: others = { nEvent = { Notify = ... } }.
		function ScriptCorrections.Hear(run, others)
			local usual = getfenv(run)
			local heard = setmetatable({}, { __index = usual, __newindex = usual })
			for place, functions in pairs(others) do
				rawset(heard, place, setmetatable(functions, { __index = function(_, name) return usual[place][name] end }))
			end
			return setfenv(run, heard)
		end
		local hear = ScriptCorrections.Hear

		local values = {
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
				local onDamage, damageTicks = ability.OnDamage, ability.damageTicks
				function ability.damageTicks(char, eruption, self, x, y, z, rank, team, cast)
					cast.eruptedAt = nGameSimulator.GetGameTime()
					return damageTicks(char, eruption, self, x, y, z, rank, team, cast)
				end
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
			end,

			-- Orcus waited without end for minions that could not come to him. After 25 seconds he goes on, and the first of
			-- them that still lives need not come any more.
			Consume = function(ability)
				local timeout, waitsSince = 25, {}
				local tick, stop = ability[nAbilityFns.Tick], ability[nAbilityFns.Deactivate]
				hear(tick, { nObjectManager = { GetObjectsOfOwner = function(orcus)
					local now = nGameSimulator.GetGameTime()
					waitsSince[orcus] = waitsSince[orcus] or now -- He asks a first time to call them
					return now - waitsSince[orcus] > timeout and {} or nObjectManager.GetObjectsOfOwner(orcus)
				end } })
				ability[nAbilityFns.Tick] = function()
					waitsSince[nAbility.GetAgentID()] = nil
					tick()
				end
				ability[nAbilityFns.Deactivate] = function()
					stop()
					for _, minion in ipairs(nObjectManager.GetObjectsOfOwner(nAbility.GetAgentID())) do
						if nGameObject.IsAlive(minion) then
							local follows = nModifier.GetFirstModifierByGUID(minion, ability.followModifier)
							if follows ~= kObjIDNone then
								nModifier.MarkForDelete(minion, follows)
							end
							break
						end
					end
				end
			end,

			-- A health obelisk held the hero until its orbs had fallen, a second longer than his part takes.
			InteractHealthObelisk = function(ability)
				hear(ability[nAbilityFns.Tick], { nGameObject = { SetGraphicsState = function(...)
					nAbility.ReleaseAgent()
					return nGameObject.SetGraphicsState(...)
				end } })
			end,

			-- An elite that rises again did so even where something keeps the dead from rising.
			Persistent_NPCAffixModifier = function(modifier)
				local handle = modifier[nAbilityFns.HandleEvent]
				modifier[nAbilityFns.HandleEvent] = function(event)
					local isRemoval = nAbility.GetAbilityEventType(event) == nAbilityEventFlags.ModifierInstanceRemoved
					return isRemoval and nGameObject.IsModifierActive(nModifier.GetMyAgentID(), nUtil.SPID("DontResurrectModifier")) or handle(event)
				end
			end,

			-- A second Tork's spores did nothing to whom the first one's had poisoned. Now each gives his own poison, and it knows
			-- its own clouds.
			SproutPoison = function(poison)
				poison.activationType = nActivationType.StacksAndCasterUnique
				poison.handledEvents = nAbilityEventFlags.StackModifier
				poison.maxStackCount = 1
				poison[nAbilityFns.HandleEvent] = function()
					return true
				end
			end,
			Sprout = function(sprout)
				local clouds = getfenv(sprout.TickCloud)

				function clouds.OnEnterPoisonCloud(tork, snapshot, rank, team)
					return function(_, enemy)
						local cloud = nThreadData.GetPrivateTable()
						if not nGameObject.ValidateHostileTarget(team, enemy) or cloud.inCloud[enemy] ~= nil then
							return
						end
						cloud.inCloud[enemy] = true
						cloud.poisons = cloud.poisons or {}
						local poison = nModifier.RequestModifier(enemy, tork, sprout.poisonDebuff, snapshot, rank)
						cloud.poisons[enemy] = poison
						nEvent.Notify({ asset = sprout.cloud_hit, objectId = enemy })
						nAbility.CallFunctionInContext(poison, sprout.IncCloudCount)
					end
				end

				local function leave(cloud, enemy)
					local poison = cloud.poisons and cloud.poisons[enemy]
					if poison and nModifier.IsModifierRunning(poison) then
						nAbility.CallFunctionInContext(poison, sprout.DecCloudCount)
					end
					if poison then
						cloud.poisons[enemy] = nil
					end
				end

				function clouds.OnExitPoisonCloud(_, enemy)
					leave(nThreadData.GetPrivateTable(), enemy)
				end

				function clouds.ClearThingsInCloud()
					local cloud = nThreadData.GetPrivateTable()
					for enemy in pairs(cloud.inCloud) do
						leave(cloud, enemy)
					end
				end
			end,

			-- The laser zones of the Citadel's guard hurt as much as it did when it came, and not as at each new zone.
			CitadelSpecialThree_LaserZone = function(zone)
				hear(zone[nAbilityFns.Tick], { nAbility = { GetAgentAttributeSnapshot = function()
					local controller = nModifier.GetFirstModifierByGUID(nAbility.GetAgentID(), zone.controllerModifier)
					return controller ~= kObjIDNone and nModifier.GetInitiatorAttributeSnapshot(controller) or nAbility.GetAgentAttributeSnapshot()
				end } })
			end,

			-- The switches of the Infinity's puzzles did nothing while an enemy near them hunted somebody.
			InteractWithSecuritySwitch = function(switch)
				hear(switch[nAbilityFns.Tick], { nAgent = { HasTargetsOnAggroList = function()
					return false
				end } })
			end,

			-- Gravity Storm's whirl stayed for its whole time when she was interrupted.
			GravityStormEffectModifier = function(modifier)
				modifier[nAbilityFns.HandleEvent] = function(event)
					if nAbility.GetAbilityEventType(event) == nAbilityEventFlags.InterruptModifier then
						modifier.ShutdownEffect()
					end
					return true
				end
			end
		}

		-- A teleporter that enemies block went on glowing under its red light.
		local function putOutTheOldLight(template)
			local dark = { [nModifier_Security_Teleporter_Passive.inactiveEffect] = true, [nModifier_Boss_Security_Teleporter_Passive.inactiveEffect] = true }
			hear(template.tick, { nGameObject = { AddEffect = function(teleporter, effect, ...)
				local own = nThreadData.GetPrivateTable()
				if dark[effect] and own.teleporterEffect then
					nGameObject.RemoveEffectIndex(teleporter, own.teleporterEffect)
				end
				return nGameObject.AddEffect(teleporter, effect, ...)
			end } })
		end

		-- The last hero standing is not caged: a dead one counts as locked away, too.
		local function spareTheLastHero()
			local mayCage = nTargetUtils.CanCageTarget
			function nTargetUtils.CanCageTarget(cager, target)
				if not mayCage(cager, target) then
					return false
				end
				local heroes, gone = nPlayer.GetPlayerControlledObjects(), 0
				for _, hero in ipairs(heroes) do
					gone = gone + (nAttribute.GetAttributeValue(hero, nAttributeType.OnLockdown) ~= 0 and 1 or 0) + (nGameObject.IsAlive(hero) and 0 or 1)
				end
				return gone <= #heroes - 2
			end
		end

		-- Who eats the dead leaves those alone that nothing can target.
		local function eatOnlyWhatCanBeTargeted()
			hear(nCondition_ShouldConsumeCorpse[1], { nGameObject = { IsCorpseFadingAway = function(corpse)
				return not nGameObject.GetIsTargetable(corpse) or nGameObject.IsCorpseFadingAway(corpse)
			end } })
		end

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
			if nTargetUtils then
				spareTheLastHero()
			end
			if nModifier_Security_Teleporter_Template then
				putOutTheOldLight(nModifier_Security_Teleporter_Template)
			end
			if nCondition_ShouldConsumeCorpse then
				eatOnlyWhatCanBeTargeted()
			end
		end
	)lua";
}
