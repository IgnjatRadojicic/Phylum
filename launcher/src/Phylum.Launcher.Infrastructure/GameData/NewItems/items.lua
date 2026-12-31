-- Phylum's add-on: what the new unique items do to a hero's ability, for the texts and the numbers the game shows.
-- The numbers (values) are the server's own; the build puts them in the place of the next line.
local values = {}
local function eightRanks(script, names)
	for _, name in ipairs(names) do
		local pair = script[name]
		if type(pair) == "table" and #pair == 2 then
			script[name] = { pair[1], pair[2], pair[1], pair[2], pair[1], pair[2], pair[1], pair[2] }
		end
	end
end
local function lastRanks(script, name, five, six, seven, eight)
	local pair = script[name]
	script[name] = { pair[1], pair[2], pair[1], pair[2], five, six, seven, eight }
end
function values.ArborealMight(ability)
	eightRanks(ability, { "manaCost", "cooldown", "manaCoefficient" })
end
function values.ArborealMightModifier(might)
	eightRanks(might, { "duration", "damagePercentReduction", "nearbyDeathDistance" })
	lastRanks(might, "maxStackCount", 5, 2, 3, 1)
	lastRanks(might, "damagePercentBuff", 0, 0, 0.15, 0.33)
	might.healthPercentBuff = { 0, 0, 0, 0, 0.05, 0.1, 0, 0 }
end
function values.Sporogenesis(spores)
	eightRanks(spores, { "manaCost", "cooldown", "manaCoefficient", "hotTickAmount" })
	spores.cloudRadius = { 8, 8, 8, 8, 12, 12, 8, 8 }
	spores.hotPerDebuff = { 3, 3, 3, 3, 3, 3, 4, 4 }
end
function values.SummonBeast(summon)
	eightRanks(summon, { "manaCost", "cooldown", "range", "manaCoefficient", "duration" })
end
function values.EnergySentinelActive(weld)
	eightRanks(weld, { "manaCost", "cooldown", "range", "manaCoefficient", "hitArcLength" })
	lastRanks(weld, "chainLeapRadius", 12, 15, 7, 10)
end
function values.FieldMedicSupport(heal)
	eightRanks(heal, { "manaCost", "cooldown", "manaCoefficient", "tickHealing" })
end
function values.FieldMedicHealthBuff(buff)
	lastRanks(buff, "duration", 1, 1, 5, 5)
end
function values.TurretTrap(place)
	eightRanks(place, { "manaCost", "cooldown", "range", "manaCoefficient" })
end
function values.VoodooTempestSupport(ability)
	eightRanks(ability, { "manaCost", "cooldown", "range", "manaCoefficient", "radius" })
end
function values.VoodooTempestWeaken(curse)
	eightRanks(curse, { "duration" })
	lastRanks(curse, "damageBuff", 0, 0, -0.5, -0.33)
	lastRanks(curse, "physicalDamageIncrease", 0.5, 0.25, 0, 0)
	lastRanks(curse, "energyDamageIncrease", 0.5, 0.25, 0, 0)
end
function values.ShadowRavagerSupport(cloak)
	eightRanks(cloak, { "manaCost", "cooldown", "manaCoefficient" })
end
function values.Fear(fear) -- The game's own; enemies use the first three
	fear.duration = { 3, 4, 5, 5, 5, 5, 1, 0.5 }
end
function values.SoulRavagerSupport(volley)
	eightRanks(volley, { "manaCost", "cooldown", "range", "manaCoefficient", "damage", "speed" })
	lastRanks(volley, "radius", 8, 8, 0, 0)
end
function values.LightningTempest_Support(bolt)
	eightRanks(bolt, { "manaCost", "range", "manaCoefficient" })
	lastRanks(bolt, "cooldown", 5, 5, 4, 4)
	lastRanks(bolt, "damage", { 10, 20 }, { 10, 20 }, { 5, 15 }, { 5, 15 })
end
function values.ScopeDebuff(open) -- The game's own; enemies use the first three
	open.duration = { 8, 10, 12, 12, 12, 12, 3, 3 }
	open.percentDamageDebuff = { 0.5, 0.75, 1, 1, 1, 1, 0.2, 0.2 }
	open.maxStackCount = { 1, 1, 1, 1, 1, 1, 1, 1 }
end
function values.ShockModifier(shock) -- The game's own, with the times Lumin's needs already
	eightRanks(shock, { "duration" })
end
function values.PlasmaSentinelSupport(column)
	eightRanks(column, { "manaCost", "cooldown", "manaCoefficient", "radius" })
	lastRanks(column, "duration", 6, 6, 8, 8)
	lastRanks(column, "damage", { 1.5, 1.5 }, { 1.5, 1.5 }, { 1.5, 1.5 }, { 1.5, 1.5 })
	lastRanks(column, "damageRepeatInterval", 0.5, 0.5, 0.25, 0.25)
end
function values.FireTempestSupport(eruption)
	for rank = 7, 8 do
		eruption.damagepertick[rank] = { 0, 0 }
		eruption.numticks[rank] = 1
	end
end
function values.QuantumState(ability)
	eightRanks(ability, { "manaCost", "duration", "cooldown", "manaCoefficient", "slowDuration", "stunDuration", "banishDuration", "aoeDamage" })
end
function values.LightspeedTempestSupport(ability)
	eightRanks(ability, { "manaCost", "cooldown", "range", "manaCoefficient", "speed" })
end
function values.TimeRavagerSupport(blink)
	eightRanks(blink, { "manaCost", "cooldown", "range", "manaCoefficient", "radius" })
	lastRanks(blink, "damage", { 12, 18 }, { 12, 18 }, { 8, 14 }, { 8, 14 })
end
function values.TimeRavagerSupportModifier(stop)
	lastRanks(stop, "duration", 0.25, 0.25, 3, 1)
end
local before = { RegisterAbility = { ArborealMight = "nAbility_ArborealMight", ArborealMightModifier = "nModifier_ArborealMight", EnergySentinelActive = "nAbility_EnergySentinel_Active", FieldMedicSupport = "nAbility_FieldMedicSupport", FireTempestSupport = "nAbility_FireTempestSupport", LightningTempest_Support = "nAbility_LightningTempest_Support", LightspeedTempestSupport = "nAbility_LightSpeedTempest_Support", PlasmaSentinelSupport = "nAbility_PlasmaSentinel_Support", QuantumState = "nAbility_QuantumState", ShadowRavagerSupport = "nAbility_ShadowRavager_Support", SoulRavagerSupport = "nAbility_SoulRavager_Support", Sporogenesis = "nAbility_Sporogenesis", SummonBeast = "nAbility_Summon_Beast", TCShieldedSentinelSupport = "nAbility_Shield_Sentinel_Support", TimeRavagerSupport = "nAbility_TimeRavager_Support", TurretTrap = "nAbility_Turret_Trap", VoodooTempestSupport = "nAbility_VoodooTempest_Support" }, RegisterModifier = { BeastPetRage = "nModifier_Beast_PetRage", Fear = "nModifier_Fear", FieldMedicHealthBuff = "nModifier_FieldMedicHealthBuff", ScopeDebuff = "nModifier_Scope_Debuff", ShockModifier = "nModifier_Shock", SporogenesisHot = "nModifier_SporogenesisHot", TimeRavagerSupportModifier = "nModifier_TimeRavagerSupport", VoodooTempestWeaken = "nModifier_VoodooTempest_Weaken" } }

local function rankOf(list, rank)
	return type(list) == "table" and list[math.min(rank, #list)] or list
end

-- What the descriptions name at ranks 5 to 8 and the game's own script does not know
local tokens = {
	TurretTrap = function(token, rank)
		local damage = nAbility_Turret_Laser.damage[1]
		return token == "minDamage" and damage[1] or token == "maxDamage" and damage[2] or token == "timer" and rank < 7 and 1 or nil
	end,
	SummonBeast = function(token, rank)
		local damage = nAbility_Beast_Pet_Attack.damage[1]
		if token == "petMinDamage" then
			return damage[1] * (rank < 7 and 0.75 or 1) * (1 + nAttribute.GetAttributeValue(nClient.GetMyPlayerObjectId(), nAttributeType.PetDamage))
		end
		return token == "petMaxDamage" and damage[2] or nil
	end,
	EnergySentinelActive = function(token)
		return token == "numWebChains" and 5 or nil
	end,
	ShadowRavagerSupport = function(token, rank)
		return token == "duration" and rankOf(nModifier_ShadowRavagerStealth.duration, rank) or token == "fearRadius" and 4 or token == "fearDuration" and rankOf(nModifier_Fear_Phylum, rank) or nil
	end,
	SoulRavagerSupport = function(token, rank)
		return token == "explodeRadius" and (rank < 7 and 4 or 0) or token == "baseProjectiles" and (rank < 7 and 1 or 3) or nil
	end,
	LightningTempest_Support = function(token, rank)
		return token == "chainLength" and (rank < 7 and 0 or 2) or token == "chainIncrease" and (rank < 7 and 0 or 33) or nil
	end,
	FieldMedicSupport = function(token, rank)
		return token == "buffAmount" and (rank < 7 and 0 or 25) or nil
	end,
	ArborealMight = function(token)
		return token == "healthBoost" and 5 or nil
	end,
	FireTempestSupport = function(token, rank)
		if token == "healingReduction" then
			return rankOf(nModifier_FireTempest_HealDebuff.percentHealingDebuff, rank) * 100
		end
		return rank >= 7 and (token == "damage" or token == "duration") and 4 or nil
	end,
	QuantumState = function(token)
		return token == "teleportRadius" and 5 or token == "teleportDistance" and 15 or nil
	end,
	Sporogenesis = function(token, rank)
		return token == "radius" and rankOf(nAbility_Sporogenesis.cloudRadius, rank) or token == "incRadius" and 50 or nil
	end
}

-- Puts our function in front of the script's TranslateToken. The script may set its own only after it registers.
local function translateFirst(script, own)
	local meta = getmetatable(script) or {}
	local theirs, parent, setter = rawget(script, "TranslateToken"), meta.__index, meta.__newindex
	local function inherited(key)
		if type(parent) == "function" then
			return parent(script, key)
		end
		return parent and parent[key]
	end
	local function translate(token, rank, ...)
		local value = own(token, rank or 1)
		if value == nil then
			local usual = theirs or inherited("TranslateToken")
			return usual and usual(token, rank, ...)
		end
		return value
	end
	rawset(script, "TranslateToken", nil)
	setmetatable(script, {
		__index = function(_, key)
			if key == "TranslateToken" then
				return translate
			end
			return inherited(key)
		end,
		__newindex = function(_, key, value)
			if key == "TranslateToken" then
				theirs = value
			else
				rawset(script, key, value)
			end
		end
	})
end

-- Tork's healing counts the debuffs since the changes to the balance, with an item or without. Savage's beast is enraged as
-- long at every rank.
local function fillIn(name, script)
	if name == "Sporogenesis" then
		script.hotTickAmount = { 12, 12 }
		for rank = 1, 8 do
			script.hotTickAmount[rank] = { 12, 12 }
		end
	elseif name == "BeastPetRage" then
		for rank = 5, 8 do
			script.duration[rank] = script.duration[4]
		end
	elseif name == "SporogenesisHot" then
		translateFirst(script, function(token, rank)
			return token == "healingInc" and rankOf(nAbility_Sporogenesis.hotPerDebuff, rank) * (nAbility_Sporogenesis.hotTicks - 1) or nil
		end)
	elseif name == "VoodooTempestWeaken" then
		script.physicalDamageIncrease, script.energyDamageIncrease = { 0.25, 0.125 }, { 0.25, 0.125 }
	elseif name == "TCShieldedSentinelPassive" then
		script.shieldStrength, script.shieldDefScale = { 25, 25, 25, 25 }, { 0.25, 0.25, 0.333, 0.333 }
	end
end

-- Each hero's texts: the ability's own name and short text (from the player's game), then those of the items
local heroes = { "VoodooTempestSupport", "TurretTrap", "TimeRavagerSupport", "ArborealMight", "PlasmaSentinelSupport", "LightningTempest_Support", "SummonBeast",
	"EnergySentinelActive", "ShadowRavagerSupport", "FireTempestSupport", "SoulRavagerSupport", "LightspeedTempestSupport", "QuantumState", "Sporogenesis", "FieldMedicSupport",
	"TCShieldedSentinelSupport" } -- The last, Titan's, has his items already: only one line of theirs is new

local place = {}
for i, name in ipairs(heroes) do
	place[name] = i
end

local function change(name, script)
	fillIn(name, script)
	if values[name] then
		values[name](script)
	end
	if name == "Fear" then
		nModifier_Fear_Phylum = script.duration
	end
	if not place[name] then
		return
	end
	local function text(which)
		return nUtil.ToGUID(string.format("0x%08x", place[name] * 256 + which))
	end
	local none, usual, first, second = nUtil.ToGUID("0"), text(2), text(4), text(5)
	script.lootGroup = nUtil.SPID("PhylumTexts")
	script.lootDescription = { none, none, none, none, text(6), text(6), text(7), text(7) }
	if name == "TCShieldedSentinelSupport" then
		return
	end
	script.localizedGroup, script.localizedName, script.localizedShortDescription = nUtil.SPID("PhylumTexts"), text(1), text(3)
	script.localizedDescription = { usual, usual, usual, usual, first, first, second, second }

	local own = tokens[name]
	if own then
		translateFirst(script, function(token, rank)
			if rank >= 5 or token == "radius" then
				return own(token, rank)
			end
		end)
	end
end

-- A script may come before this one or after it
for _, kind in ipairs({ { nAbility, "RegisterAbility" }, { nModifier, "RegisterModifier" } }) do
	local where, what = kind[1], kind[2]
	local register = where[what]
	for name, global in pairs(before[what]) do
		local script = rawget(_G, global)
		if script then
			change(name, script)
			register(name, script)
		end
	end
	where[what] = function(name, script, ...)
		change(name, script)
		return register(name, script, ...)
	end
end
