
// Include
#include "variantcheck.h"

// Game
namespace Game {
	const std::vector<VariantCheck>& VariantChecks() {
		static const std::vector<VariantCheck> checks {
			{ "item-ranks-have-their-numbers", R"lua(
				local a, m, said = nAbility.scripts, nModifier.registered, {}
				local function same(what, value, expected)
					local text = type(value) == "table" and table.concat(value, "-") or tostring(value)
					if text ~= expected then said[#said + 1] = what .. "=" .. text .. " not " .. expected end
				end
				local function ranks(what, list, ...)
					for i, expected in ipairs({ ... }) do same(what .. "@" .. (i + 4), list[i + 4], expected) end
				end
				ranks("vex-damage", a.TimeRavagerSupport.damage, "12-18", "12-18", "8-14", "8-14")
				ranks("vex-freeze", m[nUtil.SPID("TimeRavagerSupportModifier")].duration, "0.25", "0.25", "3", "1")
				ranks("goliath-leap", a.EnergySentinelActive.chainLeapRadius, "12", "15", "7", "10")
				ranks("lumin-cooldown", a.LightningTempest_Support.cooldown, "5", "5", "4", "4")
				ranks("lumin-damage", a.LightningTempest_Support.damage, "10-20", "10-20", "5-15", "5-15")
				ranks("lumin-shock", m[nUtil.SPID("ShockModifier")].duration, "3", "1", "3", "1")
				ranks("meditron-buff", m[nUtil.SPID("FieldMedicHealthBuff")].duration, "1", "1", "5", "5")
				ranks("zrin-seconds", a.PlasmaSentinelSupport.duration, "6", "6", "8", "8")
				ranks("zrin-damage", a.PlasmaSentinelSupport.damage, "1.5-1.5", "1.5-1.5", "1.5-1.5", "1.5-1.5")
				ranks("zrin-interval", a.PlasmaSentinelSupport.damageRepeatInterval, "0.5", "0.5", "0.25", "0.25")
				ranks("tork-radius", a.Sporogenesis.cloudRadius, "12", "12", "8", "8")
				ranks("tork-heals", a.Sporogenesis.hotPerDebuff, "3", "3", "4", "4")
				ranks("skar-fear", m[nUtil.SPID("Fear")].duration, "5", "5", "1", "0.5")
				ranks("arakna-radius", a.SoulRavagerSupport.radius, "8", "8", "0", "0")
				ranks("arakna-damage", a.SoulRavagerSupport.damage, "9-15", "6-12", "9-15", "6-12")
				ranks("char-ticks", a.FireTempestSupport.numticks, "4", "4", "1", "1")
				ranks("char-tick-damage", a.FireTempestSupport.damagepertick, "4-4", "4-4", "0-0", "0-0")
				ranks("char-burn", m[nUtil.SPID("FireRavagerBurn")].tickDamage, "1-1", "1-1", "4-4", "4-4")
				ranks("char-burn-ticks", m[nUtil.SPID("FireRavagerBurn")].tickDuration, "0.5", "0.5", "1", "1")
				ranks("lumin-weakness", m[nUtil.SPID("ScopeDebuff")].percentDamageDebuff, "1", "1", "0.2", "0.2")
				return #said == 0 and "good" or table.concat(said, " ")
			)lua" },
			{ "vex-item-brings-him-back", R"lua(
				local blink, said = nAbility.scripts.TimeRavagerSupport, {}
				for _, rank in ipairs({ 5, 7 }) do
					local at, places = 0, {}
					local answer = Pretend({ { nAbility, "GetRank", function() return rank end }, { nAbility, "GetAgentID", function() return 1 end }, { nAbility, "GetTargetID", function() return 9 end },
						{ nAbility, "GetAgentAttributeSnapshot", function() return 0 end }, { nAbility, "GetTargetPosition", function() return 20, 0, 0 end }, { nAbility, "PayCooldownAndMana", function() end },
						{ nAbility, "CreateAbilityEvent", function() return {} end }, { nAbility, "SendAbilityEvent", function() end }, { nAbility, "GetRankedValue", function(list) return list[rank] end },
						{ nGameObject, "GetTeam", function(id) return id end }, { nGameObject, "GetPosition", function(id) return id == 1 and at or 20, 0, 0 end }, { nGameObject, "SetAnimationState", function() end },
						{ nGameObject, "ValidateHostileTarget", function() return true end }, { nGameObject, "GetType", function() return kType_Creature end }, { nGameObject, "TakeDamage", function() return true end },
						{ nLocomotion, "FindGoodMeleePosition", function() return true, 18, 0, 0 end }, { nLocomotion, "IsPositionReachable", function() return true end },
						{ nLocomotion, "TeleportObject", function(_, x) at = x places[#places + 1] = x end }, { nObjectManager, "GetObjectsInRadius", function() return { 9 } end },
						{ nModifier, "RequestModifier", function(_, _, _, _, given) assert(given == rank) places[#places + 1] = "stops" end },
						{ nEvent, "Notify", function() end }, { nThread, "WaitForXSeconds", function() end }, { nThread, "WaitUntilTime", function() end } }, function()
							blink[nAbilityFns.Tick]()
							return "ran"
						end)
					said[#said + 1] = rank .. ":" .. table.concat(places, "+") .. (answer == "ran" and "" or tostring(answer))
				end
				local all = table.concat(said, " ")
				return all == "5:18+stops 7:18+stops+0" and "good" or all
			)lua" },
			{ "goliath-item-makes-a-web", R"lua(
				local weld, hits, damage = nAbility.scripts.EnergySentinelActive, {}, 0
				local function weave(near)
					hits, damage = {}, 0
					local answer = Pretend({ { nAbility, "GetRank", function() return 7 end }, { nAbility, "GetAgentID", function() return 1 end }, { nAbility, "GetAgentAttributeSnapshot", function() return 0 end },
						{ nAbility, "GetRankedValue", function(list) return type(list) == "table" and list[7] or list end }, { nGameObject, "GetTeam", function() return 1 end }, { nGameObject, "GetPosition", function() return 0, 0, 0 end },
						{ nGameObject, "ValidateHostileTarget", function(_, id) return id > 1 end }, { nObjectManager, "GetObjectsInRadius", function(_, _, _, radius) assert(radius == 7) return near end },
						{ math, "random", function() return 1 end }, { nEvent, "Notify", function() end }, { nThread, "WaitForXSeconds", function() end },
						{ weld, "OnChainHit", function(caster, id, _, _, step) assert(caster == 1) hits[#hits + 1] = id .. "/" .. step end } }, function() return weld.OnHitTarget(9) end)
					return table.concat(hits, " ") .. (answer == false and "" or tostring(answer))
				end
				-- Five arcs in any case, also where one would come to the first enemy again, and none without another enemy
				local many, few, alone = weave({ 9, 2, 3, 4, 5, 6 }), weave({ 9, 2 }), weave({ 9 })
				return many == "9/0 3/1 4/1 5/1 6/1 2/1" and few == "9/0 2/1 2/1 2/1 2/1 2/1" and alone == "9/0" and "good" or many .. " | " .. few .. " | " .. alone
			)lua" },
			{ "lumin-items-shock-or-open", R"lua(
				local bolt, said = nAbility.scripts.LightningTempest_Support, {}
				for _, rank in ipairs({ 5, 7 }) do
					local given, blows = {}, {}
					local answer = Pretend({ { nAbility, "GetRank", function() return rank end }, { nAbility, "GetAgentID", function() return 1 end }, { nAbility, "GetAgentAttributeSnapshot", function() return 0 end },
						{ nAbility, "GetRankedValue", function(list) return type(list) == "table" and list[rank] or list end },
						{ nTargetUtils, "ChainHitTargets", function(caster, target, _, jumps, _, _, _, hit) for step = 0, jumps do hit(caster, target + step, 0, nil, step) end end },
						{ nGameObject, "TakeDamage", function(_, id, damage) blows[#blows + 1] = id .. "/" .. string.format("%.1f", damage[2]) return true end },
						{ nModifier, "RequestModifier", function(id, _, guid) given[#given + 1] = id .. (guid == nUtil.SPID("ShockModifier") and "shock" or "open") end } }, function() return bolt.OnHitTarget(9) end)
					said[#said + 1] = rank .. ":" .. table.concat(blows, "+") .. "=" .. table.concat(given, "+") .. (answer == false and "" or tostring(answer))
				end
				local all = table.concat(said, " ")
				return all:match("^5:9/20.0=9shock 7:9/15.0%+10/[%d.]+%+11/[%d.]+=9open%+10open%+11open$") and "good" or all
			)lua" },
			{ "meditron-items-cleanse-or-guard", R"lua(
				local buff, heal, said = nModifier.registered[nUtil.SPID("FieldMedicHealthBuff")], nAbility.scripts.FieldMedicSupport, {}
				for _, rank in ipairs({ 1, 5, 7 }) do
					local given = "nothing"
					Pretend({ { nAbility, "GetRank", function() return rank end }, { nAbility, "GetAgentID", function() return 1 end }, { nAbility, "GetRankedValue", function(list) return type(list) == "table" and list[rank] or list end },
						{ nModifier, "GetMyAgentID", function() return 1 end }, { nThread, "WaitForever", function() end },
						{ nAttribute, "AddAttributeModifier", function(_, kind, value) given = (kind == nAttributeType.DamageReduction and "guard" or kind == nAttributeType.MaxHealth and "health" or kind) .. value end } }, buff[nAbilityFns.Tick])
					said[#said + 1] = rank .. ":" .. given
				end
				local all = table.concat(said, " ")
				return all == "1:health0.25 5:nothing 7:guard0.25" and "good" or all
			)lua" },
			{ "skar-items-cleanse-or-frighten", R"lua(
				local cloak, said = nAbility.scripts.ShadowRavagerSupport, {}
				for _, rank in ipairs({ 1, 5, 7 }) do
					local done = {}
					Pretend({ { nAbility, "GetRank", function() return rank end }, { nAbility, "GetAgentID", function() return 1 end }, { nAbility, "GetAgentAttributeSnapshot", function() return 0 end },
						{ nGameObject, "GetPosition", function() return 0, 0, 0 end }, { nGameObject, "GetTeam", function() return 1 end }, { nGameObject, "ValidateHostileTarget", function(_, id) return id > 2 end },
						{ nObjectManager, "GetObjectsInRadius", function(_, _, _, radius) assert(radius == 4) return { 1, 2, 3, 4 } end }, { nEvent, "Notify", function() end },
						{ nModifier, "GetModifiersMatchingDescriptor", function() return { 11, 13, 12 } end }, { nModifier, "MarkForDelete", function(_, id) done[#done + 1] = "ends" .. id end },
						{ nModifier, "RequestModifier", function(id, _, guid) if guid == nUtil.SPID("Fear") then done[#done + 1] = "fears" .. id end error("hides now") end } }, function()
							-- The first fear stops the pretence; what follows is the game's own
							cloak[nAbilityFns.Tick]()
						end)
					said[#said + 1] = rank .. ":" .. table.concat(done, "+")
				end
				local all = table.concat(said, " ")
				return all == "1: 5:ends13 7:fears3" and "good" or all
			)lua" },
			{ "arakna-items-explode-or-steal", R"lua(
				local volley, said = nAbility.scripts.SoulRavagerSupport, {}
				for _, case in ipairs({ { 5, 4.5, 0 }, { 5, 4.5, 1 }, { 7, 0, 0 }, { 1, 0, 0 } }) do
					local rank, away, souls, done = case[1], case[2], case[3], {}
					Pretend({ { nGameObject, "GetObjectDistance", function() return away end }, { nEvent, "Notify", function() done[#done + 1] = "bang" end },
						{ nModifier, "GetModifiersMatchingDescriptor", function() return { 11, 13, 12 } end }, { nModifier, "GetModifierGUID", function(id) return id * 10 end }, { nModifier, "GetRank", function() return 2 end },
						{ nModifier, "GetInitiatorAttributeSnapshot", function() return 0 end }, { nModifier, "MarkForDelete", function(from, id) done[#done + 1] = from .. "loses" .. id end },
						{ nModifier, "RequestModifier", function(to, from, guid, _, at) done[#done + 1] = to .. "gets" .. guid .. "from" .. from .. "@" .. at end },
						{ nGameObject, "TakeDamage", function() done[#done + 1] = "hurt" return true end }, { volley, "CalculateDamage", function() return { 1, 2 } end },
						{ nGameObject, "GetTeam", function() return 1 end }, { nGameObject, "GetAttributeSnapshot", function() return 0 end }, { nSporeLabs, "CanBeDamaged", function() return true end },
						{ nGameObject, "ValidateHostileTarget", function() return true end } }, function()
							volley.hitAreaCallback(5, 1, volley, rank, 0, 0, 0, {}, { souls = souls })
							if volley.hitTargetCallback(5, 1, 9, volley, 0, 0, 0, rank, {}, { souls = souls }, 0) == false then done[#done + 1] = "far" end
						end)
					said[#said + 1] = rank .. ":" .. table.concat(done, "+")
				end
				local all = table.concat(said, " ")
				return all == "5:bang+far 5:bang+hurt 7:1gets130from9@2+9loses13+hurt 1:hurt" and "good" or all
			)lua" },
			{ "char-items-rock-or-burn", R"lua(
				local eruption, said = nAbility.scripts.FireTempestSupport, {}
				local burn = nUtil.SPID("FireRavagerBurn")
				for _, rank in ipairs({ 1, 7 }) do
					local now, cast, blows, burns = 10, { firstTime = false }, 0, 0
					local answer = Pretend({ { nGameSimulator, "GetGameTime", function() return now end }, { nGameObject, "ValidateHostileTarget", function() return true end },
						{ nGameObject, "TakeDamage", function() blows = blows + 1 return true end }, { nModifier, "RequestModifier", function(_, _, guid) if guid == burn then burns = burns + 1 end end } }, function()
							eruption.OnDamage(1, 8, 0, 1, rank, cast)
							eruption.OnDamage(1, 9, 0, 1, rank, cast)
							now = 11
							eruption.OnDamage(1, 9, 0, 1, rank, cast)
							return "ran"
						end)
					said[#said + 1] = rank .. ":" .. blows .. "/" .. burns .. (answer == "ran" and "" or tostring(answer))
				end
				local all = table.concat(said, " ")
				return all == "1:2/0 7:2/2" and "good" or all
			)lua" },
			{ "char-item-of-rock-is-physical", R"lua(
				local eruption, source = nAbility.scripts.FireTempestSupport
				local said = Pretend({ { nAbility, "GetRank", function() return 5 end }, { nThread, "WaitForXSeconds", function() end },
					{ nAbility_TargetedAOE_Template, "tick", function(self) source = self.damageSource .. "/" .. nBit.And(self.descriptors, nDescriptors.IsPhysicalDamage) .. "/" .. nBit.And(self.descriptors, nDescriptors.IsEnergyDamage) end } }, eruption[nAbilityFns.Tick])
				local expected = nDamageSources.Physical .. "/" .. nDescriptors.IsPhysicalDamage .. "/0"
				return source == expected and eruption.damageSource == nDamageSources.Energy and "good" or tostring(source) .. " " .. tostring(said)
			)lua" },
			{ "savage-items-change-the-beast", R"lua(
				local summon, bite, said = nAbility.scripts.SummonBeast, nAbility.scripts.BeastSentinelPetAttack, {}
				for beast, rank in pairs({ [900001] = 1, [900005] = 5, [900007] = 7 }) do
					local changes, blows = {}, "one"
					Pretend({ { nAbility, "GetRank", function() return rank end }, { nAbility, "GetAgentID", function() return 1 end }, { nModifier, "GetFirstModifierByGUID", function() return 77 end },
						{ nModifier, "CallFunctionInContext", function() return beast end }, { ModifierEngine, "AddAttributeChange", function(_, kind, share) changes[#changes + 1] = kind .. "x" .. share end } }, summon[nAbilityFns.Deactivate])
					local answer = Pretend({ { nAbility, "GetAgentID", function() return beast end }, { bite, "GetDamage", function() return { 4, 7 } end }, { nAbility_Beast_Pet_Attack, "tick", function() end }, { bite, "tick", function(self)
						if self:GetAdditionalTargets() > 0 then
							local half = self:GetDamage()
							blows = half[1] .. "-" .. half[2] .. "/" .. self.additionalTargetsRange .. "/" .. self.additionalTargetsAngle
						end
					end } }, function() bite[nAbilityFns.Tick]() return "ran" end)
					said[#said + 1] = rank .. ":" .. #changes .. ":" .. blows .. (answer == "ran" and "" or tostring(answer))
				end
				table.sort(said)
				local all = table.concat(said, " ")
				return all == "1:0:one 5:4:one 7:0:2-3.5/6/180" and "good" or all
			)lua" },
			{ "zrin-item-lights-the-pets", R"lua(
				local column, said = nAbility.scripts.PlasmaSentinelSupport, {}
				for _, rank in ipairs({ 1, 5, 7 }) do
					local blows, waited, lit = 0, 0, 0
					local answer = Pretend({ { nAbility, "GetRank", function() return rank end }, { nAbility, "GetAgentID", function() return 1 end }, { nAbility, "GetAgentAttributeSnapshot", function() return 0 end },
						{ nAbility, "GetRankedValue", function(list) return type(list) == "table" and list[rank] or list end }, { nAbility, "ReleaseAgent", function() end }, { nAttribute, "GetAttributeValue", function() return 0 end },
						{ nObjectManager, "GetObjectsOfOwner", function() return { 3 } end }, { nObjectManager, "IsValidObject", function() return true end },
						{ nObjectManager, "GetObjectsInRadius", function(_, _, _, radius) assert(radius == 5) return { 1, 3, 9 } end },
						{ nGameObject, "GetType", function() return kType_Creature end }, { nGameObject, "IsAlive", function() return true end }, { nGameObject, "GetTeam", function() return 1 end },
						{ nGameObject, "GetPosition", function() return 0, 0, 0 end }, { nGameObject, "ValidateHostileTarget", function(_, id) return id == 9 end },
						{ nGameObject, "AddEffect", function() lit = lit + 1 end }, { nGameObject, "RemoveEffect", function() end },
						{ nGameObject, "TakeDamage", function(_, _, damage) assert(damage[1] == 1.5) blows = blows + 1 end },
						{ nThread, "WaitForXSeconds", function(time) waited = waited + time end }, { nThread, "CreateThreadForObject", function(_, run, ...) run(...) end } }, function() column.TimeToHitAction(column) return "ran" end)
					said[#said + 1] = rank .. ":" .. lit .. "/" .. blows .. "/" .. waited .. (answer == "ran" and "" or tostring(answer))
				end
				local all = table.concat(said, " ")
				return all == "1:1/0/0 5:2/11/5.5 7:1/0/0" and "good" or all
			)lua" },
			{ "seraph-items-change-the-turret", R"lua(
				local place, laser, said = nAbility.scripts.TurretTrap, nAbility.scripts.TurretLaser, {}
				for turret, rank in pairs({ [910001] = 1, [910005] = 5, [910007] = 7 }) do
					local kind = "none"
					local function shoots(name) return function(self) kind = name .. (self and self.tickTime and "/" .. self.tickTime or "") end end
					Pretend({ { nAbility, "GetRank", function() return rank end }, { nAbility, "GetAgentID", function() return 2 end }, { nAbility_Trap_Template, "tick", function() end } }, place[nAbilityFns.Tick])
					local answer = Pretend({ { nAbility, "GetAgentID", function() return turret end }, { nGameObject, "GetOwnerID", function() return 2 end },
						{ laser, "tick", shoots("beam") }, { nAbility_Turret_Laser, "tick", shoots("laser") }, { nAbility_Projectile_Template, "tick", shoots("missile") } }, function() laser[nAbilityFns.Tick]() return "ran" end)
					said[#said + 1] = rank .. ":" .. kind .. (answer == "ran" and "" or tostring(answer))
				end
				table.sort(said)
				local all = table.concat(said, " ")
				return all == "1:laser/0 5:beam/1 7:missile" and "good" or all
			)lua" },
			{ "char-late-comers-miss-the-first-blast", R"lua(
				local eruption, first = nAbility.scripts.FireTempestSupport, 0
				local now, cast = 10, { firstTime = false }
				local said = Pretend({ { nGameSimulator, "GetGameTime", function() return now end }, { nGameObject, "ValidateHostileTarget", function() return true end },
					{ nGameObject, "TakeDamage", function() first = first + 1 return true end }, { nModifier, "RequestModifier", function() end },
					{ nGameObject, "GetAttributeSnapshot", function() return 0 end }, { nAttribute, "GetAttributeValue", function() return 0 end }, { nObjectManager, "GetObjectsInRadius", function() return {} end },
					{ nGameObject, "MarkForDelete", function() end }, { nEvent, "Notify", function() end }, { nThread, "WaitForXSeconds", function() now = now + 1 end } }, function()
						eruption.damageTicks(1, 5, eruption, 0, 0, 0, 1, 1, cast)
						now = 11
						eruption.OnDamage(1, 9, 0, 1, 1, cast)
						return "ran"
					end)
				return said == "ran" and first == 0 and cast.eruptedAt == 10 and "good" or tostring(said) .. " " .. first
			)lua" },
			{ "titan-item-gives-the-full-bonus-around", R"lua(
				local tick = getfenv(nAbility.scripts.TCShieldedSentinelSupport[nAbilityFns.Tick]).nAbility_Shield_Sentinel_Support
				local function at(rank) return Pretend({ { nAbility, "GetRank", function() return rank end } }, function() return tick.aoeCoefficient end) end
				local all = string.format("%.3f %.3f %.3f %.3f", at(1), at(5), at(7), at(8))
				return all == "0.025 0.025 0.050 0.050" and "good" or all
			)lua" },
			{ "the-last-hero-is-not-caged", R"lua(
				local function cages(heroes, dead, locked)
					return tostring(Pretend({ { nGameObject, "GetTeam", function() return 2 end }, { nGameObject, "ValidateHostileTarget", function() return true end },
						{ nPlayer, "IsPlayerControlledObject", function() return true end }, { nPlayer, "GetPlayerControlledObjects", function() return heroes end },
						{ nAttribute, "GetAttributeValue", function(id) return id == locked and 1 or 0 end }, { nGameObject, "IsAlive", function(id) return id ~= dead end },
						{ nGameDirector, "IsHordeActive", function() return false end } }, function() return nTargetUtils.CanCageTarget(9, 1) end))
				end
				local all = table.concat({ cages({ 1, 2 }), cages({ 1, 2 }, 2), cages({ 1, 2 }, nil, 2), cages({ 1, 2, 3 }, 2), cages({ 1 }) }, " ")
				return all == "true false false true false" and "good" or all
			)lua" },
			{ "orcus-stops-waiting", R"lua(
				local consume = nAbility.scripts.Consume
				local ended = 0
				local said = Pretend({ { nAbility, "GetAgentID", function() return 1 end }, { nObjectManager, "GetObjectsOfOwner", function() return { 5, 6, 7 } end }, { nGameObject, "IsAlive", function(id) return id ~= 5 end },
					{ nModifier, "GetFirstModifierByGUID", function(id) return id == 1 and kObjIDNone or id * 10 end }, { nModifier, "MarkForDelete", function(_, id) ended = ended + id end } }, function()
						consume[nAbilityFns.Deactivate]()
						return "ran"
					end)
				return said == "ran" and ended == 60 and "good" or tostring(said) .. " " .. ended
			)lua" },
			{ "elites-stay-dead-where-nothing-rises", R"lua(
				local persistent, asked = nModifier.registered[nUtil.SPID("Persistent_NPCAffixModifier")], 0
				local function falls(refused)
					asked = 0
					Pretend({ { nAbility, "GetAbilityEventType", function() return nAbilityEventFlags.ModifierInstanceRemoved end }, { nModifier, "GetMyAgentID", function() return 1 end },
						{ nAbility, "GetAbilityEventGUIDData", function() return 7 end }, { nThreadData, "GetPrivateTable", function() return { modifierID = 7 } end }, { nAbility, "GetRank", function() return 1 end },
						{ nGameObject, "IsModifierActive", function() return refused end }, { nModifier, "RequestModifier", function() asked = asked + 1 return 8 end } }, function() return persistent[nAbilityFns.HandleEvent]({}) end)
					return asked
				end
				local all = falls(false) .. " " .. falls(true)
				return all == "1 0" and "good" or all
			)lua" },
			{ "corpses-out-of-reach-are-not-eaten", R"lua(
				local function eats(targetable)
					return tostring(Pretend({ { nCondition, "GetProperty", function(_, name) return name == "Radius" and 20 or 2 end }, { nGameObject, "GetPosition", function() return 0, 0, 0 end },
						{ nObjectManager, "GetObjectsInRadius", function() return { 5 } end }, { nObjectManager, "IsValidObject", function() return true end }, { nGameObject, "GetIsTargetable", function() return targetable end },
						{ nGameObject, "IsAlive", function() return false end }, { nGameObject, "IsCorpseFadingAway", function() return false end }, { nPlayer, "IsPlayerControlledObject", function() return false end },
						{ nModifier, "GetFirstModifierByGUID", function() return kObjIDNone end }, { nGameObject, "GetHitDescriptors", function() return 0 end } }, function() return nCondition_ShouldConsumeCorpse[1](1) end))
				end
				local all = eats(true) .. " " .. eats(false)
				return all == "true false" and "good" or all
			)lua" },
			{ "two-torks-poison-the-same-enemy", R"lua(
				local sprout, requested, counts, nextId = nAbility.scripts.Sprout, {}, {}, 0
				local clouds, mine = getfenv(sprout.TickCloud)
				local said = Pretend({ { nThreadData, "GetPrivateTable", function() return mine end }, { nGameObject, "ValidateHostileTarget", function() return true end }, { nEvent, "Notify", function() end },
					{ nModifier, "RequestModifier", function(enemy, tork) requested[#requested + 1] = tork .. ">" .. enemy nextId = nextId + 1 return nextId end }, { nModifier, "IsModifierRunning", function() return true end },
					{ nAbility, "CallFunctionInContext", function(id, what) counts[id] = (counts[id] or 0) + (what == sprout.IncCloudCount and 1 or -1) end } }, function()
						local first, second = { inCloud = {} }, { inCloud = {} }
						mine = first clouds.OnEnterPoisonCloud(1, 0, 1, 1)(5, 9)
						mine = second clouds.OnEnterPoisonCloud(2, 0, 1, 1)(6, 9)
						mine = first clouds.OnExitPoisonCloud(5, 9)
						clouds.ClearThingsInCloud()
						return "ran"
					end)
				local all = table.concat(requested, " ") .. " " .. tostring(counts[1]) .. " " .. tostring(counts[2])
				return said == "ran" and all == "1>9 2>9 0 1" and "good" or tostring(said) .. " " .. all
			)lua" },
			{ "missile-turret-reaches-farther", R"lua(
				local place, laser, said = nAbility.scripts.TurretTrap, nAbility.scripts.TurretLaser, {}
				for turret, rank in pairs({ [920001] = 1, [920005] = 5, [920007] = 7 }) do
					Pretend({ { nAbility, "GetRank", function() return rank end }, { nAbility, "GetAgentID", function() return 2 end }, { nAbility_Trap_Template, "tick", function() end } }, place[nAbilityFns.Tick])
					Pretend({ { nGameObject, "GetOwnerID", function() return 2 end } }, function() said[#said + 1] = rank .. ":" .. AbilityApi.Range(laser, 1, turret) end)
				end
				table.sort(said)
				local all = table.concat(said, " ") .. " " .. AbilityApi.Range(laser, 1)
				return all == "1:10 5:10 7:35 10" and "good" or all
			)lua" }
		};
		return checks;
	}
}
