
// Include
#include "scriptbalance.h"

// Game
namespace Game {
	const char* const scriptBalance = R"lua(
		ScriptBalance = {}

		-- Tables go by rank for a hero's ability, by difficulty (Onslaught, Invasion, Apocalypse) for an enemy's.
		local function set(changes)
			return function(script)
				for name, value in pairs(changes) do
					script[name] = value
				end
			end
		end

		-- Enough for the taunting hero to come first whatever others have done. The end of the taunt takes it away again.
		local taunt = set { aggro = 10000000 }

		local values = {
			-- Heroes
			VoodooTempestWeaken = set { physicalDamageIncrease = { 0.25, 0.125 }, energyDamageIncrease = { 0.25, 0.125 } },
			Sporogenesis = set { hotTickAmount = { { 12, 12 }, { 12, 12 } }, hotPerDebuff = { 3, 3 } },
			TCShieldedSentinelPassive = set { shieldStrength = { 25, 25, 25, 25 }, shieldDefScale = { 0.25, 0.25, 0.333, 0.333 } },
			EntanglingRush = set { hitGap = 3 },
			ChargedFistTaunt = taunt,
			Modifier_TCShieldedSentinelActive_Taunt = taunt,
			TauntModifier = taunt,
			CitadelSpecificTwo_TauntModifier = taunt,
			RoarTaunt = taunt,
			BeastPetRoarTaunt = taunt,

			-- Orcus and his minions
			VerdanthBoss_GroundSlam = set { cooldown = { 25, 22.5, 20 } },
			VerdanthBossMelee = set { damage = { { 14, 20 }, { 18, 24 }, { 24, 30 } } },
			VerdanthBossDamageReductionModifier = set { damageReductionPercent = { 0.75, 0.8, 0.9 } },
			VerdanthBossMinionMelee = set { damage = { { 2, 5 }, { 4, 8 }, { 6, 12 } }, hitArcLength = 1.25 },

			-- Other enemies
			CitadelBossPassive = set { spawnChancePerTick = { 0.2, 0.2, 0.25 } },
			CitadelSpecialTwo_StunModifier = set { duration = { 0.1, 1.5, 2 } },
			CastScopeBurn = set { cooldown = { 8, 8, 8 } },
			ScopeBurn = set { duration = { 6, 6, 6 }, tickDamage = { { 4, 4 }, { 4, 4 }, { 7, 7 } } },
			ScaldronBasicFirebomb_FirebombDot = function(burn)
				burn.duration = 4 * nScaldronBasicMonk_Firebomb.tickDuration + 0.1 -- Four ticks
				burn.maxStackCount = { 2, 3, 3 }
			end,
			Thorns_NPCAffixModifier = function(thorns)
				thorns.damageReflectionPercent = { 20, 30, 40 }
				thorns.descriptors = nBit.Or(thorns.descriptors, 2 ^ 19) -- IgnoreDamageBuff (attributes.h)
			end
		}

		-- Tork's spores heal by what they cleansed: hotPerDebuff a tick for each debuff, hotTickAmount at most, and
		-- nothing without one.
		local function sporesTouch(tork, snapshot, friend)
			local spores = nAbility_Sporogenesis
			nEvent.Notify({ asset = spores.friendlyImpact, objectId = friend })
			local debuffs = nModifier.GetModifiersMatchingDescriptor(friend, nDescriptors.IsDebuff)
			for _, debuff in ipairs(debuffs) do
				nModifier.MarkForDelete(friend, debuff)
			end
			if #debuffs > 0 then
				local heal = nModifier.RequestModifier(friend, tork, spores.hotBuff, snapshot)
				nModifier.CallFunctionInContext(heal, function()
					nThreadData.CreatePrivateTable().cleansed = #debuffs
				end)
			end
		end

		local functions = {
			-- Titan's second item: enemies near the target get the full bonus of his stats, and not half of it.
			TCShieldedSentinelSupport = function(blast)
				local tick = blast[nAbilityFns.Tick]
				local heard = setmetatable({}, { __index = function(_, name)
					return name == "aoeCoefficient" and nAbility.GetRank() >= 7 and 0.05 or blast[name]
				end })
				setfenv(tick, setmetatable({ nAbility_Shield_Sentinel_Support = heard }, { __index = getfenv(tick) }))
			end,

			Sporogenesis = function(spores)
				spores[nAbilityFns.Tick] = function()
					local tork, snapshot = nAbility.GetAgentID(), nAbility.GetAgentAttributeSnapshot()
					nGameObject.SetAnimationState(tork, spores.castAnimation)
					nThread.WaitUntilTime(spores.timetohit, snapshot)
					nEvent.Notify({ asset = spores.effect, objectId = tork })
					local x, y, z = nGameObject.GetPosition(tork)
					local team = nGameObject.GetTeam(tork)
					for _, friend in ipairs(nObjectManager.GetObjectsInRadius(x, y, z, nAbility.GetRankedValue(spores.cloudRadius), nSporeLabs.damageableObjectTypes)) do
						if nGameObject.ValidateFriendlyTarget(team, friend) then
							sporesTouch(tork, snapshot, friend)
						end
					end
					nThread.WaitUntilTime(spores.timetorelease, snapshot)
				end
			end,

			SporogenesisHot = function(heal)
				heal[nAbilityFns.Tick] = function()
					local spores = nAbility_Sporogenesis
					local friend, snapshot = nAbility.GetAgentID(), nModifier.GetInitiatorAttributeSnapshot()
					-- Noted right after the request, which may be a moment after this begins
					while not (nThreadData.GetPrivateTable() or {}).cleansed do
						coroutine.yield()
					end
					local most = nAbility.GetRankedValue(spores.hotTickAmount)[1]
					local amount = math.min(nAbility.GetRankedValue(spores.hotPerDebuff) * nThreadData.GetPrivateTable().cleansed, most)
					for tick = 1, spores.hotTicks do
						if tick > 1 then
							nThread.WaitForXSeconds(spores.hotTimePerTick, snapshot)
						end
						nGameObject.HealDamage(snapshot, friend, { amount, amount }, heal.healingCoefficient, heal.descriptors)
					end
				end
			end
		}

		function ScriptBalance.OnRegister(name, script)
			if values[name] then
				values[name](script)
			end
		end

		function ScriptBalance.OnLoaded()
			for name, change in pairs(functions) do
				local script = nModifier.registered[nUtil.SPID(name)]
				if script then
					change(script)
				end
			end
		end

		-- The chance of rare and epic items at the end: a gold medal counts a little less, each further planet a little more.
		function ScriptBalance.OnLootRules(rules)
			rules.GoldMultiplier = 5
			rules.ChainBonusPerAdditionalPlanet = 5
		end
	)lua";
}
