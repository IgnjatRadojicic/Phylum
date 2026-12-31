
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
				ranks("char-burn", m[nUtil.SPID("CryosBasicFieryBurn")].duration, "3", "3", "4", "4")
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
				local many, few = weave({ 9, 2, 3, 4, 5, 6 }), weave({ 9, 2 })
				return many == "9/0 3/1 4/1 5/1 6/1" and few == "9/0 2/1 2/1" and "good" or many .. " | " .. few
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
				return all:match("^5:9/20.0=9shock 7:9/15.0%+10/[%d.]+%+11/[%d.]+=9open%+9open%+10open%+10open%+11open%+11open$") and "good" or all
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
				local burn = nUtil.SPID("CryosBasicFieryBurn")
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
					local answer = Pretend({ { nAbility, "GetAgentID", function() return beast end }, { bite, "GetDamage", function() return { 4, 7 } end }, { bite, "tick", function(self)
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
				return all == "1:1/0/0 5:2/11/6 7:1/0/0" and "good" or all
			)lua" },
			{ "seraph-items-change-the-turret", R"lua(
				local place, laser, said = nAbility.scripts.TurretTrap, nAbility.scripts.TurretLaser, {}
				for turret, rank in pairs({ [910001] = 1, [910005] = 5, [910007] = 7 }) do
					local kind = "none"
					local function shoots(name) return function(self) kind = name .. (self and self.tickTime and "/" .. self.tickTime or "") end end
					Pretend({ { nAbility, "GetRank", function() return rank end }, { nAbility, "GetAgentID", function() return 2 end }, { nAbility_Trap_Template, "tick", function() end } }, place[nAbilityFns.Tick])
					local answer = Pretend({ { nAbility, "GetAgentID", function() return turret end }, { nGameObject, "GetOwnerID", function() return 2 end },
						{ laser, "tick", shoots("beam") }, { nAbility_Projectile_Template, "tick", shoots("missile") } }, function() laser[nAbilityFns.Tick]() return "ran" end)
					said[#said + 1] = rank .. ":" .. kind .. (answer == "ran" and "" or tostring(answer))
				end
				table.sort(said)
				local all = table.concat(said, " ")
				return all == "1:beam/0 5:beam/1 7:missile" and "good" or all
			)lua" }
		};
		return checks;
	}
}
