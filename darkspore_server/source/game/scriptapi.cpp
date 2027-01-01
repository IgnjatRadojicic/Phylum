
// Include
#include "conditionregistry.h"
#include "config.h"
#include "difficultytuning.h"
#include "gamefile.h"
#include "magicnumbers.h"
#include "instance.h"
#include "lua.h"
#include "modifiersystem.h"
#include "object.h"
#include "objectmanager.h"
#include "simstep.h"
#include "scriptbalance.h"
#include "scriptcorrections.h"
#include "scriptvariants.h"
#include "scriptgaps.h"
#include "scriptsource.h"

#include "utils/functions.h"

#include <format>
#include <filesystem>
#include <fstream>
#include <memory>

// The game's scripts refer to objects by id and expect the original client's Lua API.
// This file adapts those calls to the functions this server already has. It should only
// translate: real behaviour belongs in C++.
namespace {
	constexpr const char* setupApi = R"lua(
		setmetatable(nAbility, { __index = Ability })
		setmetatable(nLocomotion, { __index = Locomotion })

		nProjectileFlags = { kHoming = 1 }

		nTimeManager = {}
		function nTimeManager.GetSimTimeDt()
			return kSimStepSeconds
		end

		-- Scripts ask for a modifier by id. They add its functions after registering it, so these
		-- stay in the table until a modifier runs.
		nModifier = nModifier or {}
		nModifier.registered = {}
		function nModifier.RegisterModifier(name, modifier)
			ScriptCorrections.OnRegister(name, modifier)
			ScriptBalance.OnRegister(name, modifier)
			ScriptVariants.OnRegister(name, modifier)
			nModifier.registered[nUtil.SPID(name)] = modifier
		end
		function nModifier.PreloadAsset(name)
			return nUtil.GetAsset(name)
		end

		-- Scripts require files as "Folder!Name.lua"
		table.insert(package.loaders, 2, function(name)
			local folder, file = name:match("^([^!]+)!(.+)%.lua$")
			if not file then
				folder, file = "Lua", name
			end
			local directory = folder
			if folder == "Lua" or folder:match("^0x") then
				directory = "lua"
			end
			-- Many files only exist under the hash of their name, and some sit in lua/ instead of the
			-- folder they are asked by (Objectives!objective_LootCrystals.lua).
			local path
			for _, candidate in ipairs({ directory .. "/" .. file, directory .. "/" .. HashedScriptName(file),
				"lua/" .. file, "lua/" .. HashedScriptName(file), folder .. "/" .. file }) do
				path = FindGameFile("data/serverdata/" .. candidate .. ".lua")
				if path then
					break
				end
			end
			local source = path and ReadGameScript(path)
			if not source then
				-- The game asks for nine files it never shipped (and one misspelt folder, "Modifers!"),
				-- yet those scripts work in it, so a missing one loads as nothing instead of failing.
				if name:match("^[^!]+!.+%.lua$") then
					if ScriptGaps then
						ScriptGaps.Record("require." .. name)
					end
					return function() end
				end
				return nil
			end
			return loadstring(source, "@" .. path)
		end)
	)lua";

	// A missing name reads as nil, and the script only fails later, somewhere else. Watching
	// every engine table and the globals names the real gap. Values do not change.
	constexpr const char* watchApi = R"lua(
		local function watch(label, target)
			local meta = getmetatable(target)
			if meta == nil then
				meta = {}
				setmetatable(target, meta)
			elseif type(meta) ~= "table" then
				return
			end

			local fallback = meta.__index
			meta.__index = function(self, key)
				local value
				if type(fallback) == "function" then
					value = fallback(self, key)
				elseif fallback ~= nil then
					value = fallback[key]
				end
				if value == nil then
					ScriptGaps.Record(label .. "." .. tostring(key))
				end
				return value
			end
		end

		for name, value in pairs(_G) do
			if type(value) == "table" and name:match("^n%u") then
				watch(name, value)
			end
		end
		watch("global", _G)
	)lua";

	// Each running ability is a coroutine, so its context follows it across waits.
	constexpr const char* castApi = R"lua(
		local running = coroutine.running
		local casts = setmetatable({}, { __mode = "k" })
		local sequenceSteps = {}
		local nextInstanceId = 0

		-- The main thread is no coroutine, so running gives nil there.
		local function currentThread()
			return running() or casts
		end

		local function currentCast()
			return casts[currentThread()]
		end

		-- A thread started by an ability belongs to the same cast. One started by a
		-- modifier also ends with it (modifier_cryosboss_passive's spawner waits forever).
		function nThread.CreateThreadForObject(id, callback, ...)
			local cast = currentCast()
			nThread.Create(id, function(...)
				casts[running()] = cast
				if cast and cast.modifierId then
					ModifierEngine.AdoptThread(cast.modifierId)
				end
				return callback(...)
			end, ...)
		end

		-- Scripts index their rank tables from 1 (energyDefensePercent[rank]), and a squad ability
		-- comes with rank 0, so anything below 1 is rank 1.
		function ScriptRankOf(rank)
			rank = tonumber(rank)
			return (rank and rank >= 1) and rank or 1
		end

		function nAbility.BeginCast(ability, object, target, cursorPosition, rank)
			nextInstanceId = nextInstanceId + 1
			local id = object:GetId()
			-- Where the caster stands decides where shots start. Never lets the trace break a cast.
			local ok, at = pcall(function()
				local p = object:GetPosition()
				local targetId = target and target:GetId() or 0
				local c = cursorPosition or p
				return string.format(" at=%.1f,%.1f,%.1f cursor=%.1f,%.1f,%.1f target=%d", p.x, p.y, p.z, c.x, c.y, c.z, targetId)
			end)
			ScriptTrace("CAST ability=" .. tostring(ability.id) .. " object=" .. tostring(id) .. (ok and at or ""))
			-- Each ability walks its own animation sequence: one object's abilities have sequences
			-- of different lengths, so a shared step would run past a shorter one.
			local steps = ability.animationSequence and #ability.animationSequence or 0
			local objectSteps = sequenceSteps[id] or {}
			sequenceSteps[id] = objectSteps
			local step = 0
			if steps > 0 then
				step = (objectSteps[ability] or 0) % steps
				objectSteps[ability] = (step + 1) % steps
			end
			-- Where it aims is settled when it begins (0x9e0ae0, 0xa65210): who walks on is missed by a volley that does
			-- not turn after them. A script says so (trackBetweenShots) when its caster does.
			local aim = target and not ability.alwaysUseCursorPos and target:GetPosition() or cursorPosition
			casts[running()] = {
				ability = ability,
				object = object,
				target = target,
				aim = aim and vec3.new(aim.x, aim.y, aim.z),
				cursorPosition = cursorPosition,
				rank = ScriptRankOf(rank),
				sequenceIndex = step,
				instanceId = nextInstanceId,
				startTime = nGameSimulator.GetGameTime(),
				agentSnapshot = object:GetAttributeSnapshot()
			}
		end

		-- Seconds since the running cast or modifier began. Its threads share it, so a
		-- handler can set a deadline that the modifier's own loop then checks.
		function nThread.GetDurationElapsed()
			local cast = currentCast()
			if cast and cast.startTime then
				return nGameSimulator.GetGameTime() - cast.startTime
			end
			return 0
		end

		-- The server starts a cast through ability.castTick, which sets up the cast
		-- and then runs the script's tick. It is kept apart from ability.tick because
		-- scripts call self:tick() themselves: many numbered ticks are just
		-- "return self:tick()", handing over to their template's tick, and would
		-- call themselves forever if ability.tick were replaced by the wrapper.
		local function castingTick(tick)
			return function(self, object, target, cursorPosition, rank)
				if object then
					nAbility.BeginCast(self, object, target, cursorPosition, rank)
					WatchCastEnd(currentCast(), object:GetId())
					-- The cast's Activate step runs first, in the same cast: scripts keep what their
					-- tick needs there (soulravager_active counts its shots). As modifiers do, a
					-- numbered one wins over the named one, and hasActivate = false turns it off.
					local activate = self.hasActivate ~= false and (self[nAbilityFns.Activate] or self.activate)
					if activate then
						activate(self)
					end
				end
				return tick(self)
			end
		end

		nAbility.scripts = {}
		local registerAbility = nAbility.RegisterAbility
		function nAbility.RegisterAbility(name, ability)
			ScriptCorrections.OnRegister(name, ability)
			ScriptBalance.OnRegister(name, ability)
			ScriptVariants.OnRegister(name, ability)
			-- A script that another one requires runs twice. The server casts from the first table (Ability.Register), so what
			-- OnLoaded changes has to be that one.
			if not nAbility.scripts[name] then
				nAbility.scripts[name] = ability
				-- The client's RegisterAbility and RegisterModifier are one function (0xa67d70) with one
				-- registry, and 8 modifiers register as abilities (modifier_arborealmight).
				nModifier.registered[nUtil.SPID(name)] = ability
			end
			local tick = ability.tick
			if tick then
				ability.castTick = castingTick(tick)
			end
			registerAbility(name, ability)
		end

		-- Runs however a cast ended, so what it started comes off even if its script failed
		function nAbility.EndCast(context)
			CastContext.Set(context)
			local ability = context.ability
			local deactivate = ability[nAbilityFns.Deactivate] or ability.deactivate
			if deactivate then
				deactivate(ability)
			end
			nAbility.EndCastChanges(context)
		end

		-- The attribute changes a cast made come off when it ends, as a modifier's do (0x9e11f0 -> 0x9ddd40):
		-- the pet spawns add Immobilized in Activate and leave Deactivate empty. The client holds them
		-- outside the script, so they come off even when Deactivate fails (the server calls this then).
		function nAbility.EndCastChanges(context)
			for _, change in ipairs(context.attributeChanges or {}) do
				ModifierEngine.RemoveAttributeChange(change.id, change.handle, 0)
			end
			context.attributeChanges = nil
		end

		-- Some scripts set tick by its nAbilityFns number, after they register
		function nAbility.NumberedTick(ability)
			local tick = ability[nAbilityFns.Tick]
			if tick then
				ability.castTick = castingTick(tick)
				return ability.castTick
			end
		end

		function nAbility.GetAgentID()
			return currentCast().object:GetId()
		end

		-- A modifier's caster is whoever started it, not the object it sits on
		function nAbility.GetCaster()
			local cast = currentCast()
			return cast and (cast.initiator or cast.object) or nil
		end

		CastContext = {
			Get = currentCast,
			Set = function(context)
				casts[currentThread()] = context
			end
		}

		function nAbility.GetTargetID()
			local target = currentCast().target
			return target and target:GetId() or kObjIDNone
		end

		function nAbility.GetTargetPosition()
			local aim = currentCast().aim
			return aim.x, aim.y, aim.z
		end

		function nAbility.GetAgentAttributeSnapshot()
			local cast = currentCast()
			return cast.agentSnapshot or cast.object:GetAttributeSnapshot()
		end

		function nAbility.GetAbilityInstanceID()
			return currentCast().instanceId
		end

		function nAbility.GetAnimationSequenceIndex()
			return currentCast().sequenceIndex
		end

		-- 0 without a cast (client 0xa65470): a behavior asks too (nScaldronBasicNestle_Wander).
		function nAbility.GetRank()
			local cast = currentCast()
			return cast and cast.rank or 0
		end

		function nAbility.GetRankedValue(value)
			return GetRankedValueHelper(value, nAbility.GetRank())
		end

		-- A script makes an object cast another ability: a summon, a charge's hit, a pet's attack.
		-- It starts at once in its own cast, and skips the cost and cooldown of a cast the player asks for.
		function nAbility.RequestAbility(ability, agentId, targetId, x, y, z, rank)
			local agent = agentId and agentId ~= kObjIDNone and nObjectManager.GetObject(agentId) or nil
			if not agent then
				return
			end
			-- false, not nil: the engine side cannot take nil for an object it may not get.
			local target = targetId and targetId ~= kObjIDNone and nObjectManager.GetObject(targetId) or false
			agent:UseAbility(ability, target, vec3.new(x or 0, y or 0, z or 0), rank)
		end

		-- What a cast costs, as the ability's script gives it. AbilityCost (abilitycost.h) adds the
		-- caster's part. The game's own nAbility.GetManaCost (global.lua) finds the ability by its
		-- namespace, so it is used when that name leads back to this ability.
		AbilityApi = {}

		-- The client keeps a cooldown for each rank, and reads a plain number into the first only (0xa0f750): above rank 1
		-- such an ability has none, and only its swing holds the next one up. A film of 3-2 shows the captain (cooldown = 2,
		-- rank 2, Frenzied) punch every 1.14 s; his swing takes 1.07.
		local function cooldownAt(value, rank)
			if type(value) == "number" then
				return rank <= 1 and value or 0
			end
			return GetRankedValueHelper(value or 0, rank) or 0
		end

		function AbilityApi.CostData(ability, agentId, rank)
			local manaCost
			if ability.namespace and rawget(_G, ability.namespace) == ability then
				manaCost = nAbility.GetManaCost(ability.namespace, agentId, rank)
			else
				manaCost = GetRankedValueHelper(ability.manaCost or 0, rank)
			end
			local manual = nCooldownType ~= nil and ability.cooldownType ~= nil and ability.cooldownType == nCooldownType.Manual
			return manaCost or 0,
				GetRankedValueHelper(ability.manaCoefficient or 0, rank) or 0,
				cooldownAt(ability.cooldown, rank),
				manual,
				cooldownAt(ability.cooldownVariance, rank),
				AbilityApi.ReleaseOf(ability, rank, (sequenceSteps[agentId] or {})[ability] or 0)
		end

		-- What an enemy or a turret can reach may depend on which one it is (rangeOf, ScriptVariants). Below 0: nothing now.
		function AbilityApi.Range(ability, rank, agent)
			local own = agent and agent ~= 0 and ability.rangeOf and ability.rangeOf(agent)
			if own then
				return own
			end
			local range = GetRankedValueHelper(ability.range or 0, rank)
			return type(range) == "number" and range or 0
		end

		function AbilityApi.ReleaseTime(ability, rank)
			local time = GetRankedValueHelper(ability.timetorelease or 0, rank)
			return type(time) == "number" and time or 0
		end

		-- An attack of several strikes has a time for each, and its timetorelease says nothing about them: 2 s for the
		-- lightning rogue's, whose strikes take 0.4 to 0.8. Strikes count from 0 and start over after the last.
		function AbilityApi.ReleaseOf(ability, rank, strike)
			local steps = ability.animationSequence
			if not steps or #steps == 0 then
				return AbilityApi.ReleaseTime(ability, rank)
			end
			return tonumber(steps[strike % #steps + 1].release) or 0
		end

		-- How long the cast that the object has just begun keeps it busy.
		function AbilityApi.HoldTime(ability, rank, objectId)
			local nextStrike = (sequenceSteps[objectId] or {})[ability] or 0
			return AbilityApi.ReleaseOf(ability, rank, nextStrike - 1)
		end

		function nAbility.GetAbilityAttributeValue(agentId, abilityId)
			local agent = agentId and agentId ~= kObjIDNone and nObjectManager.GetObject(agentId) or nil
			return agent and agent:GetAbilityAttributeValue(abilityId) or 0
		end

		function nAbility.TargetInRangeAtStart()
			return true
		end

		function nAbility.GetTimeToReleaseLua(ability)
			local sequence = ability.animationSequence
			local step = sequence and sequence[currentCast().sequenceIndex + 1]
			return step and step.release or 0
		end
	)lua" R"lua(
		function nAbility.PlayAnimationSequence()
			local cast = currentCast()
			local step = cast.ability.animationSequence[cast.sequenceIndex + 1]
			if step then
				cast.object:SetAnimationState(step.animationstate)
			end
		end

		-- Cooldowns are sent by the server's ability reply for now
		-- Private storage for whatever is running, kept across waits
		nThreadData = {}
		local looseData = setmetatable({}, { __mode = "k" })

		local function dataOwner()
			local thread = running() or casts
			local cast = casts[thread]
			if cast then
				return cast
			end
			looseData[thread] = looseData[thread] or {}
			return looseData[thread]
		end

		-- The server calls this when a thread goes back to its pool. The thread is used
		-- again for other work, which must not find this one's cast or private data.
		function CastContext.Forget(thread)
			casts[thread] = nil
			looseData[thread] = nil
		end

		-- An AI behavior's steps each run on a thread of their own, but keep their data together: what
		-- Wander picks in its first step, its second walks to.
		function CastContext.ShareData(thread, data)
			looseData[thread] = data
		end

		-- A name gives a separate table. The engine fills "RequestModifierParams" with the table a
		-- modifier was requested with (RequestModifier's sixth argument: the knockback's direction).
		local function namedTables(owner)
			owner.namedTables = owner.namedTables or {}
			return owner.namedTables
		end

		function nThreadData.CreatePrivateTable(name)
			local owner = dataOwner()
			if name ~= nil then
				namedTables(owner)[name] = {}
				return owner.namedTables[name]
			end
			owner.privateTable = {}
			return owner.privateTable
		end

		-- Nothing until the script has made one (0x9ff350). Scripts ask that way whether to start counting.
		function nThreadData.GetPrivateTable(name)
			local owner = dataOwner()
			if name == nil then
				return owner.privateTable
			end
			local tables = namedTables(owner)
			if tables[name] == nil and name == "RequestModifierParams" then
				local params = owner.properties and owner.properties[1]
				tables[name] = type(params) == "table" and params or {}
			end
			return tables[name]
		end

		local function setData(key, value)
			(nThreadData.GetPrivateTable() or nThreadData.CreatePrivateTable())[key] = value
		end

		-- In a modifier, a number nobody set is the value its RequestModifier passed, numbered from 0
		-- like GetFloatProperty (Shadow Ravager's vulnerability reads the hit's damage as GetFloat(0)).
		local function getData(key)
			local value = (nThreadData.GetPrivateTable() or {})[key]
			if value == nil and type(key) == "number" then
				local properties = dataOwner().properties
				local passed = properties and properties[key + 1]
				value = type(passed) == "number" and passed or nil
			end
			return value
		end

		nThreadData.SetInt, nThreadData.GetInt = setData, getData
		nThreadData.SetFloat, nThreadData.GetFloat = setData, getData
		nThreadData.SetGUID, nThreadData.GetGUID = setData, getData

		function nDebug.IsAbilityDebugEnabled()
			return false
		end

		-- A manual ability (cooldownType Manual) pays for its cast when its script says so. Every
		-- other ability paid when the cast began, so its call does nothing: a cast pays once. The
		-- lightning and missile tempests and the sleep mushroom call it without being manual.
		function nAbility.PayCooldownAndMana()
			local cast = currentCast()
			if not (cast and cast.object and cast.ability and cast.ability.id) or cast.paid then
				return
			end
			local ability = cast.ability
			if nCooldownType and ability.cooldownType == nCooldownType.Manual then
				cast.paid = true
				cast.object:PayForCast(ability.id, cast.rank, nThread.GetDurationElapsed())
			end
		end

		-- Cooldown changes, as the client's own nAbility functions make them (see CooldownTable).
		-- An ability is an id, or a name as the client also takes it.
		local function cooldownAbility(ability)
			if type(ability) == "string" then
				return nUtil.SPID(ability)
			end
			return tonumber(ability)
		end

		local function cooldownAgent(agentId)
			return agentId and agentId ~= kObjIDNone and nObjectManager.GetObject(agentId) or nil
		end

		function nAbility.ResetAbilityCooldown(agentId, ability, targetId, rank)
			local agent, id = cooldownAgent(agentId), cooldownAbility(ability)
			if agent and id then
				agent:RestartCooldown(id, tonumber(rank) or 1)
			end
		end

		function nAbility.AddCooldownTime(agentId, ability, seconds)
			local agent, id = cooldownAgent(agentId), cooldownAbility(ability)
			if agent and id then
				agent:ShiftCooldown(id, (tonumber(seconds) or 0) * 1000)
			end
		end

		function nAbility.RemoveCooldownTime(agentId, ability)
			local agent = cooldownAgent(agentId)
			if agent then
				agent:ClearCooldown(cooldownAbility(ability))
			end
		end

		function nAbility.ScaleCooldownTime(agentId, scale, ability)
			local agent = cooldownAgent(agentId)
			if agent then
				agent:ScaleCooldown(tonumber(scale) or 1, cooldownAbility(ability))
			end
		end

		-- Scripts read this back with GetAbilityEventType. No script fills the event's slots.
		function nAbility.CreateAbilityEvent(eventType)
			return { eventType = eventType }
		end

		-- SendAbilityEvent(event, agentId): delivered at once, to the agent's running casts and
		-- modifiers (0x9df330). Quantum Blink sends BreakRoot to its own agent this way.
		function nAbility.SendAbilityEvent(event, agentId)
			local eventType = event and tonumber(event.eventType)
			agentId = tonumber(agentId)
			if eventType and agentId and agentId ~= kObjIDNone then
				ModifierEngine.SendEvent(agentId, eventType)
			end
		end

		-- A cast or modifier can take control of its agent, as a resurrect does while it channels
		-- (Darkspore.exe 0xa65320, 0xa65360). The client reads no argument and binds the agent of the
		-- cast that calls it. Scripts ask IsControlledByAbility, so a pet leaves its owner alone then.
		-- Approximate: the server does not stop the agent's own actions while it is bound.
		local boundBy = {}
		local function agentOf(cast)
			return cast and cast.object and cast.object:GetId() or nil
		end

		function nAbility.BindAgent(_)
			local cast = currentCast()
			if cast and cast.modifierId then
				ModifierEngine.Bind(cast.modifierId)
			end
			local id = agentOf(cast)
			if id then
				boundBy[id] = cast
			end
		end

		function nAbility.ReleaseAgent(_)
			nThread.ReleaseAgent()
			local cast = currentCast()
			if cast and cast.modifierId then
				ModifierEngine.LetGo(cast.modifierId)
			end
			local id = agentOf(cast)
			if id and boundBy[id] == cast then
				boundBy[id] = nil
			end
		end

		function nAbility.IsControlledByAbility(id)
			local cast = id and boundBy[id]
			if not cast then
				return false
			end
			-- Ids are used again, so the bound cast must still belong to the same object.
			if cast.object ~= nObjectManager.GetObject(id) then
				boundBy[id] = nil
				return false
			end
			return true
		end

		-- Whether a cast with this instance id still runs (global.lua's debug drawing waits on it).
		function nAbility.IsAbilityRunning(instanceId)
			for _, cast in pairs(casts) do
				if type(cast) == "table" and cast.instanceId == instanceId then
					return true
				end
			end
			return false
		end

		-- An ability's script by its id, which is nUtil.SPID of the name it registered with.
		local function abilityScript(ability)
			if type(ability) == "table" then
				return ability
			end
			-- A running modifier's id, as GetModifiersMatchingDescriptor hands out (Expunge reads its namespace).
			local context = ability ~= nil and ModifierEngine.GetContext(ability)
			if context and context.ability then
				return context.ability
			end
			local registered = nModifier.registered and nModifier.registered[ability]
			if registered then
				return registered
			end
			for name, script in pairs(nAbility.scripts) do
				if nUtil.SPID(name) == ability then
					return script
				end
			end
			return nil
		end

		function nAbility.GetAbilityNamespace(ability)
			local script = abilityScript(ability)
			return script and script.namespace or nil
		end

		-- The descriptor bits the client keeps for an ability (0xa65a50).
		function nAbility.GetDescriptors(ability)
			local script = abilityScript(ability)
			return script and script.descriptors or 0
		end

		-- A property of the cast's ability by name. The client looks it up in the ability's
		-- definition (0xa676b0); the server has the script's fields.
		function nAbility.GetProperty(name)
			local cast = currentCast()
			local ability = cast and cast.ability
			return ability and ability[name] or nil
		end

		-- A cast attacks with its agent's attributes as they were when it began (0x9e0ae0), until it takes
		-- them again (0xa66630). Life drains raise LifeSteal, take them, and lower it before they hit.
		function nAbility.RetakeAgentSnapshot()
			local cast = currentCast()
			cast.agentSnapshot = cast.object:GetAttributeSnapshot()
			return cast.agentSnapshot
		end
		function nAbility.DebugDrawDamageArc() end
		function nDebug.Assert() end
		function nDebug.LogToConsole() end
		function nDebug.DrawLine() end

		-- Plays an effect for the players. Nearly every hit, muzzle and area effect goes through here.
		nEvent = nEvent or {}
		function nEvent.Notify(event)
			if event then
				Game.Notify(event)
			end
		end

		-- The same for one player, by slot (0xa115d0).
		function nEvent.NotifyPlayer(event, player)
			if event then
				Player.Notify(player, event)
			end
		end

		-- Planet affixes are loaded for their tables but never run. See docs/objectives.md.
		nAffix = nAffix or {}
		function nAffix.RegisterAffix() end

		-- The maps name events for using an object, but none of the campaign's listens for one. See docs/events.md.
		function nEvent.NotifyOptionalInteractibleEvent() end
	)lua";

	constexpr const char* objectApi = R"lua(
		local function get(id)
			return id and id ~= kObjIDNone and nObjectManager.GetObject(id) or nil
		end

		local function unpackVector(vector)
			return vector.x, vector.y, vector.z
		end

		-- Anything not listed below takes an id and matches a server Object method by name.
		setmetatable(nGameObject, {
			__index = function(_, name)
				return function(id, ...)
					local object = get(id)
					local method = object and object[name]
					if method then
						return method(object, ...)
					end
					if object then
						ScriptGaps.Record("nGameObject." .. name)
					end
				end
			end
		})

		function nGameObject.GetPosition(id)
			local object = get(id)
			if object then
				return unpackVector(object:GetPosition())
			end
			return 0, 0, 0
		end

		-- Client 0xa01190: 0 when there is no such object (a charge cast with no target adds both radii).
		function nGameObject.GetFootprintRadius(id)
			local object = get(id)
			return object and object:GetFootprintRadius() or 0
		end

		-- A deactivate step removes effects it may never have added (ZelemBossBlink); nil removes nothing.
		function nGameObject.RemoveEffect(id, effect, hardStop)
			local object = get(id)
			if object and effect ~= nil then
				return object:RemoveEffect(effect, hardStop)
			end
			return 0
		end

		-- The client reads the team as a number (0xa02dd0, lua_tonumber), so a missing one is team 0:
		-- a missile whose caster is gone gets GetTeam's no value (MissileTempestActive).
		function nGameObject.SetTeam(id, team)
			local object = get(id)
			if object then
				object:SetTeam(tonumber(team) or 0)
			end
		end

		-- The client takes the source as an id or an object (0xa03020).
		function nGameObject.MirrorBaseAttributes(petId, source)
			local pet = get(petId)
			if type(source) ~= "userdata" then
				source = get(source)
			end
			if pet and source then
				pet:MirrorBaseAttributes(source)
			end
		end

		function nGameObject.GetFacing(id)
			local object = get(id)
			if object then
				return unpackVector(object:GetFacing())
			end
			return 0, 0, 0
		end
		nGameObject.GetObjectDirection = nGameObject.GetFacing

		-- The client raises an error for a missing object (0xa01090).
		function nGameObject.GetRightDirection(id)
			local object = get(id)
			if not object then
				error("GetRightDirection: no object " .. tostring(id))
			end
			return object:GetRightDirection()
		end

		function nGameObject.SetIsTargetable(id, isTargetable)
			local object = get(id)
			if object then
				object:SetTargetable(isTargetable == true)
			end
		end

		-- Fills its health (0xa02800), as the elites' scripts do once they have raised its maximum.
		function nGameObject.FullHealObject(id)
			local object = get(id)
			if object then
				object:SetHealth(object:GetMaxHealth())
			end
		end

		function nGameObject.MakeElite(id)
			local object = get(id)
			if object then
				object:MakeElite()
			end
		end

		-- Ours, not EA's (ScriptCorrections)
		function nGameObject.GiveEliteTraits(id)
			Game.GiveEliteTraits(id)
		end

		-- 1 without an object (0xa02340).
		function nGameObject.GetNPCRank(id)
			local object = get(id)
			return object and object:GetNPCRank() or 1
		end

		function nGameObject.IsSameSpecies(id, otherId)
			local object, other = get(id), get(otherId)
			return object ~= nil and other ~= nil and object:IsSameSpecies(other)
		end

		-- GetIsTargetable(id): the client asks the object (0xa03320), false when there is none.
		function nGameObject.GetIsTargetable(id)
			local object = get(id)
			return object ~= nil and object:IsTargetable()
		end

		-- AddDependency(a, b): the client sets one flag (+0x98) on both objects (0xa03e60). Nothing on
		-- the server reads it yet, so it is left out until that use is known.
		function nGameObject.AddDependency() end

		-- Taunts and calls for help. The last argument, a reason ("Taunt"), only names it.
		function nGameObject.AddAggroForObject(id, targetId, amount)
			local object, target = get(id), get(targetId)
			if object and target then
				object:AddThreat(target, amount)
			end
		end

		-- How much the object hates itself, not the second one its callers ask about: the client looks up
		-- its own id (0xa02c20), so this is always 0 and Entangle's call for help adds its bare amount.
		function nGameObject.GetAggroForObject(id)
			local object = get(id)
			return object and object:GetThreat(id) or 0
		end

		function nGameObject.AlertObject(id, targetId)
			local object, target = get(id), get(targetId)
			if object and target then
				object:Alert(target)
			end
		end

		function nGameObject.OverrideFirstAggro(id, ability)
			local object = get(id)
			if object then
				object:OverrideOpening(ability)
			end
		end

		function nGameObject.IgnoreFirstAggro(id)
			local object = get(id)
			if object then
				object:SkipOpening()
			end
		end

		function nGameObject.SetAggroDelegate(id, delegateId)
			local object = get(id)
			if object then
				object:SetAggroDelegate(delegateId or 0)
			end
		end

		function nGameObject.GetAggroDelegate(id)
			local object = get(id)
			return object and object:GetAggroDelegate() or 0
		end

		-- GetObjectAngleRad(id, otherId): the turn from the object's facing to the other object, about
		-- the up axis, from 0 to 2 pi (client 0xa0da40). Nothing when either one is missing, as there.
		function nGameObject.GetObjectAngleRad(id, otherId)
			local object, other = get(id), get(otherId)
			if not object or not other then
				return
			end

			local from, to = object:GetPosition(), other:GetPosition()
			local fx, fy = nGameObject.GetFacing(id)
			if fx * fx + fy * fy < 0.000001 then
				fx, fy = 0, 1
			end
			local angle = math.atan2(to.y - from.y, to.x - from.x) - math.atan2(fy, fx)
			return angle % (2 * math.pi)
		end
		function nGameObject.GetObjectAngleDeg(id, otherId)
			local angle = nGameObject.GetObjectAngleRad(id, otherId)
			return angle and math.deg(angle)
		end

		function nGameObject.GetCenterPoint(id)
			local object = get(id)
			if object then
				return unpackVector(object:GetCenterPoint())
			end
			return 0, 0, 0
		end

		-- The server keeps no terrain, so where an object stands is already on the ground.
		nGameObject.GetGroundPosition = nGameObject.GetPosition

		local function forward(method, fallback)
			return function(id, ...)
				local object = get(id)
				if object then
					return object[method](object, ...)
				end
				return fallback
			end
		end

		nGameObject.GetManaPoints = forward("GetMana", 0)
		nGameObject.GetMaxManaPoints = forward("GetMaxMana", 0)
		nGameObject.SetManaPoints = forward("SetMana")
		nGameObject.GetIsStealthed = forward("IsStealthed", false)
		nGameObject.KillObject = forward("Kill")
		nGameObject.GetHitDescriptors = forward("GetHitDescriptors", 0)
		nGameObject.GetHitDirection = forward("GetHitDirection", 0)
		nGameObject.IsCorpseFadingAway = forward("IsCorpseFadingAway", false)
		nGameObject.SetCorpseFadingAway = forward("SetCorpseFadingAway")
		nGameObject.SetDeathTimer = forward("SetDeathTimer")
		nGameObject.SetTargetID = forward("SetTargetId")
		nGameObject.GetTargetID = forward("GetTargetId", 0)
		nGameObject.GetGraphicsScale = forward("GetGraphicsScale", 1)
		nGameObject.IsChanneling = forward("IsChanneling", false)
		nGameObject.GetAssetNameWithType = forward("GetNounName")

		-- Being pulled looks like that and not like walking (modifier_pull).
		function nGameObject.SetOverrideMoveAnimationState(id, animation)
			local object = get(id)
			if object then
				object:SetOverrideMoveAnimation(nUtil.GetAsset(animation or ""))
			end
		end
		function nGameObject.ResetOverrideMoveAnimationState(id)
			local object = get(id)
			if object then
				object:SetOverrideMoveAnimation(0)
			end
		end

		-- Back to how it waited before it saw anyone (0xa01e00).
		function nGameObject.SetAnimationStateToPreAggroIdle(id)
			local object = get(id)
			local idle = object and object:GetPreAggroIdle() or 0
			if idle ~= 0 then
				object:SetAnimationState(idle)
			end
		end
	)lua" R"lua(
		-- Copies and the resurrected give nothing.
		function nGameObject.MarkCantDropLoot(id)
			local object = get(id)
			if object then
				object:SetCanDropLoot(false)
			end
		end
		function nGameObject.MarkNotWorthXP(id)
			local object = get(id)
			if object then
				object:SetWorthExperience(false)
			end
		end

		function nGameObject.CompareIDs(first, second)
			return first > second and 1 or first < second and -1 or 0
		end

		-- The client keeps one flag for it and reads the value as Lua truth.
		function nGameObject.SetIsVisible(id, visible)
			local object = id and id ~= kObjIDNone and nObjectManager.GetObject(id) or nil
			if object then
				object:SetVisible(visible and true or false)
			end
		end

		-- Scripts never read these four values, only hand them back to the functions here.
		function nGameObject.GetOrientation(id)
			local object = get(id)
			if object then
				local orientation = object:GetOrientation()
				return orientation.x, orientation.y, orientation.z, orientation.w
			end
			return 0, 0, 0, 1
		end

		function nGameObject.SetOrientation(id, x, y, z, w)
			local object = get(id)
			if object then
				object:SetOrientation(quat.new(w or 1, x or 0, y or 0, z or 0))
			end
		end

		-- Scripts give an animation as a name or an id
		function nGameObject.SetAnimationState(id, animation, ...)
			local object = get(id)
			if object then
				if type(animation) == "string" then
					animation = nUtil.GetAsset(animation)
				end
				return object:SetAnimationState(animation, ...)
			end
		end

		function nGameObject.MarkForDelete(id)
			local object = get(id)
			if object then
				object:MarkForDeletion()
			end
		end

		function nGameObject.HasInteractableUsesLeft(id)
			local object = get(id)
			return object ~= nil and object:HasInteractableUsesLeft()
		end

		function nGameObject.IncrementNumTimesUsed(id)
			local object = get(id)
			if object then
				object:IncrementNumTimesUsed()
			end
		end

		function nGameObject.SetGraphicsState(id, state)
			local object = get(id)
			if object then
				object:SetGraphicsState(tonumber(state) or 0)
			end
		end

		-- What an obelisk gives: types are nDropTypes put together (client 0xa035c0).
		function nGameObject.DropStuffForObject(id, targetId, types)
			local object, target = get(id), get(targetId)
			if object and target then
				object:DropLoot(target, types)
			end
		end

		function nGameObject.IsMarkedForDelete(id)
			local object = get(id)
			return not object or object:IsMarkedForDeletion()
		end

		function nGameObject.SetOwnerID(id, ownerId)
			local object = get(id)
			if object then
				object:SetOwnerObject(get(ownerId))
			end
		end

		function nGameObject.GetMaxHitPoints(id)
			local object = get(id)
			return object and object:GetMaxHealth() or 0
		end

		-- Edge to edge, as the client's (0xa0b5c0): the centres' distance less both footprints, never below 0.
		function nGameObject.GetObjectDistance(firstId, secondId)
			local first, second = get(firstId), get(secondId)
			if not first or not second then
				return 0
			end
			local from, to = first:GetPosition(), second:GetPosition()
			local x, y, z = to.x - from.x, to.y - from.y, to.z - from.z
			local gap = math.sqrt(x * x + y * y + z * z) - first:GetFootprintRadius() - second:GetFootprintRadius()
			return math.max(gap, 0)
		end

		-- A random spot for the agent around an object. The client answers nothing without either.
		function nGameObject.GetPositionWithinRangeOfObject(agentId, objectId, range, inCircle)
			local agent, object = get(agentId), get(objectId)
			if agent and object then
				return object:GetNearbySpot(range, inCircle and true or false)
			end
		end

		function nGameObject.GetHitPoints(id)
			local object = get(id)
			return object and object:GetHealth() or 0
		end

		-- Shots that aim ahead ask how their target moves (InterceptPoint of TargetUtils.lua).
		function nGameObject.GetLinearVelocity(id)
			local object = get(id)
			if object then
				return unpackVector(object:GetVelocity())
			end
			return 0, 0, 0
		end

		function nGameObject.GetMarkerID(id)
			local object = get(id)
			return object and object:GetMarkerId() or 0
		end

		function nGameObject.DropObject(noun, sourceId)
			Game.DropObject(noun, sourceId)
		end

		function nGameObject.UndeployPlayerObject(id)
			local object = get(id)
			if object then
				object:Undeploy()
			end
		end

		function nGameObject.GetNPCType(id)
			local object = get(id)
			return object and object:GetNpcType() or 0
		end

		function nGameObject.GetOwnerID(id)
			local object = get(id)
			local owner = object and object:GetOwnerObject()
			return owner and owner:GetId() or kObjIDNone
		end

		-- The client has no IsPet; the original server's is not known. A pet here is a creature that
		-- another creature owns, such as a summon: the templates then add the owner's PetDamage.
		-- A projectile has an owner too, but is no creature.
		function nGameObject.IsPet(id)
			local object = get(id)
			local owner = object and object:GetOwnerObject()
			return owner ~= nil and owner ~= object and object:IsCreature() and owner:IsCreature()
		end

		function nGameObject.IsAlive(id)
			local object = get(id)
			return object ~= nil and object:GetHealth() > 0
		end

		-- A shot that something shot down (0xa03700).
		function nGameObject.TriggerFalseCollision(id)
			local object = get(id)
			if object then
				Locomotion.EndFlight(object)
			end
		end

		-- The server never marks a corpse as vaporized (corpse state 2, 0xa02ac0).
		function nGameObject.IsVaporized()
			return false
		end

		function nGameObject.HasAbilityWithDescriptor(id, descriptors)
			return nAgent.HasAbilityWithDescriptor(id, descriptors)
		end

		-- Whether something it reacts to happened to it lately. See Stimuli.
		function nGameObject.IsStimulusActive(id, flag)
			return nAgent.IsStimulusActive(id, flag)
		end

		-- Scripts pass the caster's team, not the caster (nGameObject.GetTeam(agent), or a stored myTeam).
		function nGameObject.ValidateHostileTarget(team, targetId)
			local target = get(targetId)
			return target ~= nil and target:GetHealth() > 0 and target:GetTeam() ~= team
		end

		function nGameObject.ValidateFriendlyTarget(team, targetId)
			local target = get(targetId)
			return target ~= nil and target:GetHealth() > 0 and target:GetTeam() == team
		end

		function nGameObject.TakeDamage(snapshot, targetId, damage, damageType, damageSource, coefficient, descriptors, multiplier, x, y, z)
			local target = get(targetId)
			if not target then
				return false, 0, false
			end
			local direction = x and vec3.new(x, y, z) or nil
			-- With no caster there is no attacker (a hazard), so the victim gets no DealtDamage event.
			-- False and not nil, which the call would refuse.
			local attacker = nAbility.GetCaster() or false
			return target:TakeDamage(attacker, snapshot or false, damage, damageType or 0, damageSource or 0, coefficient or 0, descriptors or 0, multiplier, direction)
		end

		-- An amount is one number, or a table with the lowest and highest
		-- Scaled by the healer unless told not to (0xa025c0), and without a snapshot as by nobody.
		function nGameObject.HealDamage(snapshot, targetId, amount, coefficient, descriptors, isScaled, canResurrect)
			local target = get(targetId)
			if not target then
				return 0, false
			end
			local range = type(amount) == "table" and amount or { amount or 0, amount or 0 }
			local healer = nAbility.GetCaster() or target
			return target:Heal(healer, snapshot or false, range, coefficient or 0, descriptors or 0, isScaled ~= false, canResurrect == true)
		end

		nAttribute = nAttribute or {}
		function nAttribute.GetHealthMultiplierForDifficulty()
			return nGameSimulator.GetHealthMultiplier()
		end
		function nAttribute.GetAttributeValue(id, attribute)
			local object = get(id)
			return object and object:GetAttributeValue(ModifierEngine.AttributeFromScript(attribute)) or 0
		end

		-- A value from an attribute snapshot (such as a modifier's initiator), as from a live object.
		function nAttribute.GetAttributeValue_FromSnapshot(snapshot, attribute)
			if type(snapshot) ~= "userdata" then
				return 0
			end
			return snapshot:GetValue(ModifierEngine.AttributeFromScript(attribute)) or 0
		end

		-- A copy of an object's attributes now; an object made by a script gives the snapshot it was made with.
		-- Beast pet enrage and the firewall passive take one each time they deal damage.
		function nAttribute.CreateAttributeSnapshot_FromObject(id)
			local object = get(id)
			return object and object:GetAttributeSnapshot() or nil
		end

		function nAttribute.GetPrimaryAttributeValue(id)
			local object = get(id)
			return object and object:GetPrimaryAttributeValue() or 0
		end

		nPlayer = nPlayer or {}
		function nPlayer.PickUpResurrectOrb(orbId)
			Game.PickUpResurrectOrb(orbId)
		end

		-- With more players each would roll a number; the server gives it to the one who picked it up.
		function nPlayer.PlayersRollForLoot(itemId, playerId)
			Game.TakeItem(playerId, itemId)
		end

		function nPlayer.PickupCrystal(playerId, crystalId)
			Game.TakeCrystal(playerId, crystalId)
		end

		function nPlayer.IsPlayerControlledObject(id)
			local object = get(id)
			return object ~= nil and object:IsPlayerControlled()
		end

		function nObjectManager.IsValidObject(id)
			return get(id) ~= nil
		end
	)lua";

	// What the level's objectives count (Objectives), and what other scripts tell them.
	constexpr const char* objectiveApi = R"lua(
		local contexts = {}

		-- Runs a function as the objective, so it finds that one's private data.
		function nObjective.CallFunctionInContext(objectiveId, callback, ...)
			local previous = CastContext.Get()
			contexts[objectiveId] = contexts[objectiveId] or { objectiveId = objectiveId }
			CastContext.Set(contexts[objectiveId])
			local ok, result = pcall(callback, ...)
			CastContext.Set(previous)
			if not ok then
				error(result, 0)
			end
			return result
		end

		function nObjective.SetObjectiveIntData(player, index, value, sendUpdate, showNotification)
			nObjective.SetObjectiveIntDataFromSPID(CastContext.Get().objectiveId, player, index, value, sendUpdate, showNotification)
		end

		function nObjective.CreateObjectiveEvent(type)
			return { type = type, data = {} }
		end

		function nObjective.DestroyObjectiveEvent() end

		for _, kind in ipairs({ "Int", "Float", "GUID" }) do
			nObjective["SetObjectiveEvent" .. kind .. "Data"] = function(event, slot, value)
				event.data[slot] = value
			end
			nObjective["GetObjectiveEvent" .. kind .. "Data"] = function(event, slot)
				return event.data[slot] or 0
			end
		end
	)lua";

	// The game's scripts pass positions as x, y, z. Server functions take and return a vec3.
	// Modifiers are scripts like abilities, and run with the same kind of context. The rules for
	// them live in ModifierManager, and ModifierSystem runs them.
	constexpr const char* modifierApi = R"lua(
		local function get(id)
			return id and id ~= kObjIDNone and nObjectManager.GetObject(id) or nil
		end

		local function contextOf(id)
			if id == nil then
				return CastContext.Get()
			end
			return ModifierEngine.GetContext(id)
		end

		local function instanceOf(id)
			if id ~= nil then
				return id
			end
			local context = CastContext.Get()
			return context and context.modifierId or 0
		end

		-- A script can set a function by its nAbilityFns number or by its name
		local function scriptFunction(modifier, number, name, flag)
			if modifier[flag] == false then
				return nil
			end
			return modifier[number] or modifier[name]
		end

		ModifierApi = {}

		-- The coroutines a modifier's tick runs in, each with that modifier's context: coroutines are
		-- used again, and a later cast in one has another context.
		local tickContexts = setmetatable({}, { __mode = "k" })

		-- Whether the running script may move the object. Only a modifier's tick can be refused, while
		-- another modifier controls the object (0x9ffa90).
		function ModifierApi.MayMove(object)
			local context = tickContexts[coroutine.running()]
			return context == nil or context ~= CastContext.Get() or ModifierEngine.Controls(context.modifierId, object)
		end

		function ModifierApi.Start(context)
			CastContext.Set(context)
			context.startTime = nGameSimulator.GetGameTime()
			local modifier = context.ability
			local activate = scriptFunction(modifier, nAbilityFns.Activate, "activate", "hasActivate")
			if activate then
				activate(modifier)
			end
			local tick = scriptFunction(modifier, nAbilityFns.Tick, "tick", "hasTick")
			if tick then
				-- The client runs Activate at once but only readies Tick's thread (0x9dda00), which the
				-- scheduler first resumes on the next update (0x8f10c0): a trap made by CreateObject
				-- has its team and owner by then (modifier_pipeBomb_Passive reads its team in Tick).
				nThread.Sleep(0)
				tickContexts[coroutine.running()] = context
				local begun = nGameSimulator.GetGameTime()
				tick(modifier)
				local isIdle = context.staysWhenIdle and nGameSimulator.GetGameTime() == begun
				-- A tick that returns ends a modifier with no duration (why ticks end in WaitForever);
				-- the pet burrow's Deactivate deletes the pet.
				if context.endsWithTick and not isIdle then
					ModifierEngine.End(context.modifierId)
				end
			end
		end

		function ModifierApi.Stop(context)
			CastContext.Set(context)
			local modifier = context.ability
			local deactivate = scriptFunction(modifier, nAbilityFns.Deactivate, "deactivate", "hasDeactivate")
			if deactivate then
				deactivate(modifier)
			end
		end

		-- The event reads and writes as the modifier too, because handlers use their one argument as both
		function ModifierApi.Stack(context)
			CastContext.Set(context)
			local modifier = context.ability
			local handler = scriptFunction(modifier, nAbilityFns.HandleEvent, "handleEvent", "hasHandleEvent")
			if handler then
				local event = setmetatable({ eventType = nAbilityEventFlags.StackModifier }, { __index = modifier, __newindex = modifier })
				context.handled = handler(event) == true
			end
		end

		function nAbility.GetAbilityEventType(event)
			return event and event.eventType
		end

		local function canUse(modifier, agent, initiator, rank)
			if modifier.CanUseModifier then
				return modifier.CanUseModifier(agent, initiator, rank) ~= false
			elseif modifier.canUseModifier then
				return modifier:canUseModifier(agent, initiator, rank) ~= false
			end
			return true
		end

		local function hasFlag(flags, flag)
			return flag ~= nil and nBit.And(flags or 0, flag) ~= 0
		end

		-- An event (see AbilityEventDelivery) for a running modifier or cast whose script lists its
		-- type in handledEvents. As with stacking, the event reads as the script too. The client
		-- starts the answer at true, so only an explicit false ends the script (0x9deca0); one
		-- that returns nothing keeps running.
		function ModifierApi.HandleEvent(context, data)
			context.endsByEvent = false
			CastContext.Set(context)
			local script = context.ability
			if not hasFlag(script.handledEvents, data.eventType) then
				return
			end
			-- Only the numbered function: the client has no "handleEvent" string and never calls the
			-- named one (a script that has only that one hears nothing, as in the client).
			local handler = script.hasHandleEvent ~= false and script[nAbilityFns.HandleEvent] or nil
			if handler then
				local who = context.modifierId and (" modifier=" .. context.modifierId) or (" cast=" .. tostring(context.instanceId))
				ScriptTrace("EVENT type=" .. data.eventType .. who .. " from=" .. tostring(data.guids[1]))
				local event = setmetatable({ eventType = data.eventType, guids = data.guids, floats = data.floats, ints = data.ints },
					{ __index = script, __newindex = script })
				context.endsByEvent = handler(event) == false
			end
		end

		-- A function of the modifier's script that the engine calls for an answer, such as AbsorbDamage.
		function ModifierApi.Answer(context, question)
			CastContext.Set(context)
			context.answer = context.ability[question.name](unpack(question, 1, 5))
		end

		-- A modifier the engine puts on an agent itself, outside any cast. Returns its id or 0.
		local function RequestByEngine(agent, guid, rank)
			-- A request keeps its cast context per coroutine, so it needs one. A plain one,
			-- not the object's own thread, so nothing that cancels the object's cast reaches it.
			local request = coroutine.create(function()
				return nModifier.RequestModifier(agent, agent, guid, nil, rank)
			end)
			local ok, id = coroutine.resume(request)
			CastContext.Forget(request)
			if not ok then
				error(id)
			end
			return (id and id ~= kObjIDNone) and id or 0
		end

		-- A class's always-on modifier (see PassiveModifiers in passivemodifiers.h). Some class
		-- data names something that is no modifier, which is left alone.
		function ModifierApi.StartPassive(agent, guid)
			local skip = not nModifier.registered[guid] and "unregistered"
				or ModifierEngine.GetFirst(agent, guid) ~= 0 and "running"
			if skip then
				ScriptTrace("PASSIVE agent=" .. agent .. " guid=" .. guid .. " skipped=" .. skip)
				return 0
			end
			local id = RequestByEngine(agent, guid, 1)
			ScriptTrace("PASSIVE agent=" .. agent .. " guid=" .. guid .. " id=" .. id)
			return id
		end

		-- The game's DeployModifier on a hero that arrives (see HeroDeploy in herodeploy.h).
		function ModifierApi.Deploy(agent, rank)
			local guid = nUtil.SPID("DeployModifier")
			if not nModifier.registered[guid] then
				ScriptTrace("DEPLOY agent=" .. agent .. " skipped=unregistered")
				return 0
			end
			local id = RequestByEngine(agent, guid, rank)
			ScriptTrace("DEPLOY agent=" .. agent .. " rank=" .. rank .. " id=" .. id)
			return id
		end

		function nAbility.CheckDescriptors_AnyMatch(descriptors, wanted)
			return nBit.And(descriptors or 0, wanted or 0) ~= 0
		end

		function nAbility.GetAbilityEventGUIDData(event, slot)
			return event and event.guids and event.guids[slot] or 0
		end

		function nAbility.GetAbilityEventFloatData(event, slot)
			return event and event.floats and event.floats[slot] or 0
		end

		function nAbility.GetAbilityEventIntData(event, slot)
			return event and event.ints and event.ints[slot] or 0
		end

		local function hasAnyFlag(flags, names)
			for _, name in ipairs(names) do
				if hasFlag(flags, nDebuffDescriptors[name]) then
					return true
				end
			end
			return false
		end
	)lua" R"lua(
		-- Approximate: which debuffs count as crowd control or block actions in the client
		local boundDebuffs = { "IsStun", "IsFear", "IsBanish", "IsSleep", "IsShock" }
		local crowdControlDebuffs = { "IsStun", "IsFear", "IsBanish", "IsSleep", "IsShock", "IsRoot", "IsSlow", "IsSilence", "IsTaunt" }

		function nModifier.RequestModifier(agent, initiator, guid, snapshot, rank, ...)
			local modifier = nModifier.registered[guid]
			local object = get(agent)
			if not modifier or not object then
				ScriptTrace("MODIFIER not-found guid=" .. tostring(guid) .. " known=" .. tostring(modifier ~= nil) .. " agent=" .. tostring(agent))
				return kObjIDNone
			end

			-- Most scripts leave the rank out. It is then that of the ability or modifier that asks (0xa65600).
			if rank == nil then
				local asking = CastContext.Get()
				rank = asking and asking.rank
			end
			rank = ScriptRankOf(rank)

			local caster = get(initiator)
			local source = caster or object
			local debuffs = modifier.debuffDescriptors
			local descriptors = modifier.descriptors
			local context = {
				ability = modifier,
				object = object,
				initiator = caster,
				initiatorId = initiator or kObjIDNone,
				guid = guid,
				rank = rank,
				snapshot = snapshot or source:GetAttributeSnapshot(),
				properties = { ... },
				descriptors = descriptors or 0,
				debuffDescriptors = debuffs or 0
			}

			-- It can read the request's properties, so it runs as the modifier it may become
			local previous = CastContext.Get()
			CastContext.Set(context)
			local allowed = canUse(modifier, agent, initiator, rank)
			CastContext.Set(previous)
			if not allowed then
				ScriptTrace("MODIFIER can-use-refused guid=" .. tostring(guid) .. " agent=" .. tostring(agent))
				return kObjIDNone
			end

			local id = ModifierEngine.Request(context, {
				guid = guid,
				seconds = GetRankedValueHelper(modifier.duration or 0, rank) or 0,
				maxStackCount = GetRankedValueHelper(modifier.maxStackCount or 0, rank) or 0,
				activation = modifier.activationType or 0,
				deactivation = modifier.deactivationType or 0,
				-- An aura is not on its agent, it only runs from it: the item that shocks attackers calls
				-- itself a shock too, and greyed out its wearer's abilities.
				bound = modifier.modifierPriority ~= nModifierPriorities.Aura and hasAnyFlag(debuffs, boundDebuffs),
				priority = tonumber(modifier.modifierPriority) or 0,
				requiresAgent = modifier.requiresAgent == true,
				endsOnInterrupt = modifier.deactivateOnInterrupt == true,
				finishesOnDeath = modifier.finishOnDeath == true,
				isBuff = hasFlag(descriptors, nDescriptors.IsBuff),
				isDebuff = hasFlag(descriptors, nDescriptors.IsDebuff),
				isRejectable = modifier.rejectable ~= false, -- Unless it says otherwise (0x9df6a6)
				isSlowOrRoot = hasAnyFlag(debuffs, { "IsSlow", "IsRoot" }),
				isDoT = hasFlag(descriptors, nDescriptors.IsDoT),
				isCrowdControl = hasAnyFlag(debuffs, crowdControlDebuffs)
			}, agent, initiator or kObjIDNone)
			return id ~= 0 and id or kObjIDNone
		end

		function nModifier.GetMyAgentID()
			return CastContext.Get().object:GetId()
		end

		function nModifier.GetMyInitiatorID()
			return CastContext.Get().initiatorId
		end

		function nModifier.GetInitiatorID(id)
			local context = contextOf(id)
			return context and context.initiatorId or kObjIDNone
		end

		function nModifier.GetInitiatorAttributeSnapshot(id)
			local context = contextOf(id)
			return context and context.snapshot
		end

		function nModifier.GetModifierInstanceID()
			return instanceOf(nil)
		end

		function nModifier.GetModifierGUID(id)
			local context = contextOf(id)
			return context and context.guid or 0
		end

		function nModifier.GetRank(id)
			local context = contextOf(id)
			return context and context.rank or 1
		end

		-- Numbered from zero. The first argument is the modifier itself.
		function nModifier.GetFloatProperty(_, index)
			return CastContext.Get().properties[index + 1]
		end

		function nModifier.GetStackCount(id)
			return ModifierEngine.GetStackCount(instanceOf(id))
		end

		function nModifier.GetMyStackCount()
			return ModifierEngine.GetStackCount(instanceOf(nil))
		end

		function nModifier.SetStackCount(count)
			ModifierEngine.SetStackCount(instanceOf(nil), count)
		end

		-- Whether there was room for one more (0xa67730).
		function nModifier.IncrementStackCount()
			local id = instanceOf(nil)
			local before = ModifierEngine.GetStackCount(id)
			ModifierEngine.SetStackCount(id, before + 1)
			return ModifierEngine.GetStackCount(id) > before
		end

		function nModifier.ResetDuration()
			ModifierEngine.ResetDuration(instanceOf(nil))
		end

		function nModifier.GetRemainingDuration(id)
			return ModifierEngine.GetRemainingSeconds(instanceOf(id))
		end

		function nModifier.IsModifierRunning(id)
			return id ~= nil and ModifierEngine.GetContext(id) ~= nil
		end

		-- Scripts pass the agent and the instance, or only the instance, or nothing for themselves.
		-- They often look the instance up first, so one that is not running means nothing to end.
		-- Despite the name it ends at once (0xa65800 calls 0x9e12d0), unless it is ending itself.
		function nModifier.MarkForDelete(...)
			local count = select("#", ...)
			local id
			if count == 0 then
				id = instanceOf(nil)
			else
				id = select(count, ...)
			end
			if type(id) == "number" and ModifierEngine.GetContext(id) ~= nil then
				ModifierEngine.End(id)
			end
		end

		function nModifier.GetFirstModifierByGUID(agent, guid)
			local id = ModifierEngine.GetFirst(agent or 0, guid or 0)
			return id ~= 0 and id or kObjIDNone
		end

		function nModifier.AgentHasModifierMatchingGUID(agent, guid)
			return ModifierEngine.GetFirst(agent or 0, guid or 0) ~= 0
		end
		nGameObject.IsModifierActive = nModifier.AgentHasModifierMatchingGUID

		local function matching(agent, field, flag)
			local found = {}
			for _, id in ipairs(ModifierEngine.GetAll(agent or 0)) do
				local context = ModifierEngine.GetContext(id)
				if context and hasFlag(context[field], flag) then
					found[#found + 1] = id
				end
			end
			return found
		end

		function nModifier.GetModifiersMatchingDescriptor(agent, flag)
			return matching(agent, "descriptors", flag)
		end

		function nModifier.CheckForModifierDebuffDescriptor(agent, flag)
			return #matching(agent, "debuffDescriptors", flag) > 0
		end

		-- Runs a function as if it were inside that modifier, then goes back. An id that is no running
		-- modifier (nil, kObjIDNone, one that ended) calls nothing, as in the client (0xa06d90 and
		-- 0xa66950 return before the call when the lookup fails). Sprout's ClearThingsInCloud relies
		-- on that: it passes a poison modifier that may have ended.
		local function finishInContext(previous, ...)
			CastContext.Set(previous)
			return ...
		end

		function nModifier.CallFunctionInContext(id, callback, ...)
			local context = id ~= nil and ModifierEngine.GetContext(id)
			if not context or type(callback) ~= "function" then
				return
			end
			local previous = CastContext.Get()
			CastContext.Set(context)
			return finishInContext(previous, callback(...))
		end
		nAbility.CallFunctionInContext = nModifier.CallFunctionInContext

		-- Without an operation a change adds. Inside a modifier it ends with the modifier. The client
		-- reads the value with lua_tonumber (0xa04000), so one that is no number adds 0
		-- (FireRavagerEnergyVulnerability passes its ranked table).
		-- In an ability it ends with the cast: the client keeps up to 32 changes on the running ability
		-- or modifier, and one past that stays (0xa04000, 0x9ddd20).
		local castChangeSlots = 32
		local function castChanges()
			local cast = CastContext.Get()
			return cast and not cast.modifierId and cast.ability and cast or nil
		end

		function nAttribute.AddAttributeModifier(id, attribute, value, operation)
			local handle = ModifierEngine.AddAttributeChange(id, attribute, tonumber(value) or 0, operation or nAttributeOp.kAdd, instanceOf(nil))
			local cast = castChanges()
			if cast and handle ~= 0 then
				cast.attributeChanges = cast.attributeChanges or {}
				if #cast.attributeChanges < castChangeSlots then
					table.insert(cast.attributeChanges, { id = id, handle = handle })
				end
			end
			return handle
		end

		function nAttribute.RemoveAttributeModifier(id, handle)
			if handle then
				ModifierEngine.RemoveAttributeChange(id, handle, instanceOf(nil))
				local cast = castChanges()
				for index, change in ipairs(cast and cast.attributeChanges or {}) do
					if change.id == id and change.handle == handle then
						table.remove(cast.attributeChanges, index)
						break
					end
				end
			end
		end
	)lua";

	constexpr const char* vectorApi = R"lua(
		local function get(id)
			return id and id ~= kObjIDNone and nObjectManager.GetObject(id) or nil
		end

		local function vector(x, y, z)
			return vec3.new(x or 0, y or 0, z or 0)
		end

		local function toIds(objects)
			local ids = {}
			for index, object in ipairs(objects) do
				ids[index] = object:GetId()
			end
			return ids
		end

		local ofType = nObjectManager.GetObjectsOfType
		function nObjectManager.GetObjectsOfType(types)
			return ofType(type(types) == "table" and types or { types })
		end

		for _, name in ipairs({ "GetObjectsInRadius", "GetObjectsInRadius_SortedByDistance" }) do
			local query = nObjectManager[name]
			-- The client reads the radius with lua_tonumber (0xa10260), so one that is no number is 0
			-- (BabyToss passes its radius table).
			-- Scripts pass one type as a number (modifier_pipeBomb_Passive: kType_Creature) or a list.
			nObjectManager[name] = function(x, y, z, radius, types)
				if type(types) == "number" then
					types = { types }
				end
				local found = toIds(query(vector(x, y, z), tonumber(radius) or 0, type(types) == "table" and types or {}))
				return found
			end
		end

		function nObjectManager.GetObjectsInRadius_SortedByFurthestDistance(x, y, z, radius, types)
			local nearest = nObjectManager.GetObjectsInRadius_SortedByDistance(x, y, z, radius, types)
			local furthest = {}
			for index = #nearest, 1, -1 do
				furthest[#furthest + 1] = nearest[index]
			end
			return furthest
		end

		-- The radius does nothing in the client, either. GetCreaturesBetweenObjects passes kType_Creature there.
		local alongLine = nObjectManager.GetObjectsAlongLine
		function nObjectManager.GetObjectsAlongLine(x1, y1, z1, x2, y2, z2, _, types)
			return toIds(alongLine(vector(x1, y1, z1), vector(x2, y2, z2), type(types) == "table" and types or {}))
		end

		-- CreateCreature(noun, creatureId, x, y, z, [value, dx, dy, dz, health]). The noun is a name or
		-- the id nUtil.GetAsset gives. The client reads the creature id as a 64-bit number and uses the
		-- value only when it is not 0; neither is used here yet.
		local createCreature = nObjectManager.CreateCreature
		function nObjectManager.CreateCreature(noun, creatureId, x, y, z, value, dx, dy, dz, health)
			local nounId = type(noun) == "string" and nUtil.SPID(noun) or tonumber(noun)
			if not nounId then
				return kObjIDNone
			end
			local direction = dx and vector(dx, dy, dz) or nil
			local id = createCreature(nounId, vector(x, y, z), direction, tonumber(health))
			if id == 0 then
				return kObjIDNone
			end
			-- A modifier's pet remembers it, so a hero swap ends the modifier and its Deactivate beams the pet out.
			local context = CastContext.Get()
			if context and context.modifierId then
				local creature = nObjectManager.GetObject(id)
				if creature then
					creature:SetSpawnModifier(context.modifierId)
				end
			end
			return id
		end

		-- Approximate: for no size in particular, while the client looks for the noun's.
		function nLocomotion.GetClosestSpawnPosition(noun, x, y, z)
			return Locomotion.ClosestGround(x or 0, y or 0, z or 0)
		end

		-- Trigger volumes (ScriptTriggerVolumes). The client calls a volume's enter, exit and stay
		-- functions with its handle and the object's id, in the script that made it, so they can
		-- still ask about their own cast. A missing function goes to the engine as false.
		local function inMakersCast(callback)
			if type(callback) ~= "function" then
				return false
			end
			local cast = CastContext.Get()
			return function(...)
				CastContext.Set(cast)
				return callback(...)
			end
		end

		local function volumeOrNil(volume)
			return volume ~= 0 and volume or nil
		end

		local attachTriggerVolume = nObjectManager.AttachTriggerVolume
		function nObjectManager.AttachTriggerVolume(id, radius, enter, exit, stay)
			if not id or id == kObjIDNone then
				return nil
			end
			return volumeOrNil(attachTriggerVolume(id, tonumber(radius) or 0,
				inMakersCast(enter), inMakersCast(exit), inMakersCast(stay)))
		end

		local createTriggerVolume = nObjectManager.CreateTriggerVolume
		function nObjectManager.CreateTriggerVolume(x, y, z, radius, enter, exit, stay)
			return volumeOrNil(createTriggerVolume(vector(x or 0, y or 0, z or 0), tonumber(radius) or 0,
				inMakersCast(enter), inMakersCast(exit), inMakersCast(stay)))
		end

		-- (x, y, z, width, length, height, facing x, y, z, enter, exit, stay). The firewall gives
		-- its scale as the length.
		local createTriggerVolumeBox = nObjectManager.CreateTriggerVolumeBox
		function nObjectManager.CreateTriggerVolumeBox(x, y, z, width, length, height, fx, fy, fz, enter, exit, stay)
			return volumeOrNil(createTriggerVolumeBox(vector(x or 0, y or 0, z or 0),
				vector(width or 0, length or 0, height or 0), vector(fx or 0, fy or 0, fz or 0),
				inMakersCast(enter), inMakersCast(exit), inMakersCast(stay)))
		end

		local destroyTriggerVolume = nObjectManager.DestroyTriggerVolume
		function nObjectManager.DestroyTriggerVolume(volume)
			if volume then
				destroyTriggerVolume(volume)
			end
		end

		-- The client ends the volume here as DestroyTriggerVolume does (Darkspore.exe 0xa00930).
		function nObjectManager.DetachTriggerVolume(_, volume)
			nObjectManager.DestroyTriggerVolume(volume)
		end

		function nObjectManager.RemoveObjectById(id)
			local object = get(id)
			if object then
				object:MarkForDeletion()
			end
		end

		local createObject = nObjectManager.CreateObject
		function nObjectManager.CreateObject(noun, x, y, z, ...)
			local object = createObject(noun, vector(x, y, z))
			if not object then
				return kObjIDNone
			end
			if select("#", ...) >= 4 then
				nGameObject.SetOrientation(object:GetId(), ...)
			end
			return object:GetId()
		end

		local rotateVector = nMathUtil.RotateVectorByAxisAngle
		function nMathUtil.RotateVectorByAxisAngle(x, y, z, axisX, axisY, axisZ, angle)
			local result = rotateVector(vector(x, y, z), vector(axisX, axisY, axisZ), angle)
			return result.x, result.y, result.z
		end

		-- The point nearest to another on the stretch between two (0x7b0ed0).
		function nMathUtil.ClosestPointOnLine(x, y, z, fromX, fromY, fromZ, toX, toY, toZ)
			local alongX, alongY, alongZ = toX - fromX, toY - fromY, toZ - fromZ
			local length = alongX * alongX + alongY * alongY + alongZ * alongZ
			local part = alongX * (x - fromX) + alongY * (y - fromY) + alongZ * (z - fromZ)
			part = length > 0 and math.min(math.max(part / length, 0), 1) or 0
			return fromX + alongX * part, fromY + alongY * part, fromZ + alongZ * part
		end

		-- How far a point is from that stretch (0x7b2010).
		function nMathUtil.DistanceToLine(x, y, z, ...)
			local nearX, nearY, nearZ = nMathUtil.ClosestPointOnLine(x, y, z, ...)
			return math.sqrt((x - nearX) ^ 2 + (y - nearY) ^ 2 + (z - nearZ) ^ 2)
		end

		local circleIntersectsArc = nMathUtil.CircleIntersectsArc
		-- Scripts give no height, and the engine function reads the radius from the third number
		function nMathUtil.CircleIntersectsArc(x, y, radius, ...)
			return circleIntersectsArc(vector(x, y, radius), radius, ...)
		end

		-- Approximate: waits it out, and the one script using this checks the target after each wait
		function nThread.WaitForNotValidTarget(seconds)
			nThread.WaitForXSeconds(seconds)
		end

		-- Scripts give the agent first and read the position as three numbers
		nThread.EngineWaitForProjectile = nThread.WaitForProjectile
		function nThread.WaitForProjectile(agent, projectile, parameters, target, validator)
			local hitId, hasHit, position, remaining = nThread.EngineWaitForProjectile(agent, projectile, parameters, target, validator)
			-- With no such shot the client only yields (0xa0fbe0): the boss's twin laser asks for its beams
			-- again after they are gone.
			if not position then
				return
			end
			if hitId == 0 then
				hitId = kObjIDNone
			end
			return hitId, hasHit, position.x, position.y, position.z, remaining
		end

		-- Scripts read where the shot landed as three numbers. What they leave out is as in the client (0xa091c0),
		-- where the first landing counts as a bounce: 4 are 3 more.
		nThread.EngineWaitForLobbedProjectile = nThread.WaitForLobbedProjectile
		function nThread.WaitForLobbedProjectile(agent, projectile, x, y, z, height, flightTime, speed, groundOnly, bounces, restitution, stopOnCreatures)
			local landed = nThread.EngineWaitForLobbedProjectile(projectile, vector(x, y, z), height or 0, flightTime or 0, speed or 0,
				groundOnly == true, math.max((bounces or 0) - 1, 0), restitution or 0.5, stopOnCreatures == true)
			if landed then
				return landed.x, landed.y, landed.z
			end
			return x, y, z
		end

		-- WaitForControlOfAgent(agent, timeout): until the modifier may move its agent (true), or the
		-- agent is gone or the time runs out (false) (client 0x9ffed0, wake test 0x9ffbc0).
		function nThread.WaitForControlOfAgent(agentId, timeout)
			timeout = tonumber(timeout) or 0
			while true do
				nThread.WaitForXSeconds(0.05)
				timeout = timeout - 0.05
				local agent = tonumber(agentId) and nObjectManager.GetObject(agentId) or nil
				if not agent or timeout <= 0 then
					return false
				end
				if ModifierApi.MayMove(agent) then
					return true
				end
			end
		end
	)lua" R"lua(
		-- WaitForNotAlive(object): sleeps until the object is gone or at 0 health, checked each update
		-- (client 0xa001d0, wake test 0xa00190). With no such object it only yields once.
		function nThread.WaitForNotAlive(objectId)
			repeat
				nThread.Sleep(0)
				local object = tonumber(objectId) and nObjectManager.GetObject(objectId) or nil
			until not object or object:GetHealth() <= 0
		end

		-- WaitForValidTargetWithinRange(object, range): sleeps until a hostile creature is within range of
		-- the object, or the object is gone (client 0xa07d50, wake test 0xa07c40 walks the object's
		-- sensed objects nearest first). A range below 0 only yields once.
		function nThread.WaitForValidTargetWithinRange(objectId, range)
			range = tonumber(range) or 0
			if range < 0 then
				nThread.Sleep(0)
				return
			end
			-- Checked once a sim step (GetSimTimeDt), not every Lua update: each check is a radius query.
			while true do
				nThread.Sleep(50)
				local object = tonumber(objectId) and nObjectManager.GetObject(objectId) or nil
				if not object then
					return
				end
				local team = object:GetTeam()
				local p = object:GetPosition()
				for _, id in ipairs(nObjectManager.GetObjectsInRadius(p.x, p.y, p.z, range, kType_Creature) or {}) do
					if id ~= objectId and nGameObject.ValidateHostileTarget(team, id) then
						return
					end
				end
			end
		end

		-- Get/SetSimDataAsInt(player, key): whole-number counters kept on the player (client 0xa055c0,
		-- 0xa05620; slot player+0x137c+key*4). The only key is nPlayerSimData.kBeastSentinelRessurections.
		nPlayer = nPlayer or {}
		local playerSimData = {}
		function nPlayer.GetSimDataAsInt(playerId, key)
			local data = playerSimData[tonumber(playerId)]
			return data and data[tonumber(key)] or 0
		end
		function nPlayer.SetSimDataAsInt(playerId, key, value)
			playerId = tonumber(playerId)
			if not playerId then
				return
			end
			playerSimData[playerId] = playerSimData[playerId] or {}
			playerSimData[playerId][tonumber(key) or 0] = math.floor(tonumber(value) or 0)
		end

		-- A delay can come as a table holding the number (Psistorm sets timetohit = { timeToHit }).
		for _, name in ipairs({ "WaitForXSeconds", "WaitUntilTime" }) do
			local wait = nThread[name]
			nThread[name] = function(seconds, ...)
				if type(seconds) == "table" then
					seconds = seconds[1]
				end
				return wait(tonumber(seconds) or 0, ...)
			end
		end

		-- Which way something lies that faces along a direction. Approximate: on level ground, where the
		-- client also leans it with the terrain at the position (0xa0c3a0).
		function nMathUtil.GetQuaternionFromFacingAndPosition(x, y, z, positionX, positionY, positionZ)
			local half = math.atan2(-(x or 0), y or 1) / 2
			return 0, 0, math.sin(half), math.cos(half)
		end

		local transformVector = nMathUtil.TransformVector
		function nMathUtil.TransformVector(x, y, z, orientationX, orientationY, orientationZ, orientationW)
			local orientation = quat.new(orientationW or 1, orientationX or 0, orientationY or 0, orientationZ or 0)
			local result = transformVector(vector(x, y, z), orientation)
			return result.x, result.y, result.z
		end

		-- Locomotion functions take an object, then a position, then anything else
		for _, name in ipairs({
			"TeleportObject", "JumpInDirection", "SlideToPoint", "MoveToPointExact", "MoveToCircleEdge",
			"MoveToPointWithinRange", "ApplyExternalVelocity", "TurnToFace", "SetTargetPosition",
			"MoveToPointWhileFacingTarget"
		}) do
			local move = Locomotion[name]
			nLocomotion[name] = function(id, x, y, z, ...)
				local object = get(id)
				if object then
					return move(object, vector(x, y, z), ...)
				end
			end
		end
		nGameObject.SetTargetPosition = nLocomotion.SetTargetPosition

		-- A shot is sent another way: how fast, and from where on (0xa0b1c0, 0xa0b120).
		function nGameObject.SetLinearVelocity(id, x, y, z)
			local object = get(id)
			if object then
				object:SetLinearVelocity(vector(x, y, z))
			end
		end

		function nGameObject.SetInitialDirection(id, x, y, z)
			local object = get(id)
			if object then
				Locomotion.Deflect(object, vector(x, y, z))
			end
		end

		-- These answer whether the script may move the object, and do nothing when it may not.
		for _, name in ipairs({
			"FollowAsPet", "Stop", "ClearExternalVelocity", "SlideToPoint", "JumpInDirection", "MoveToPointExact",
			"MoveToCircleEdge", "MoveToPointWithinRange", "ApplyExternalVelocity", "MoveToObject",
			"MoveToPointWhileFacingTarget"
		}) do
			local move = nLocomotion[name]
			nLocomotion[name] = function(id, ...)
				local object = get(id)
				if not object or not ModifierApi.MayMove(object) then
					return false
				end
				return move(id, ...) ~= false
			end
		end

		-- TeleportAndFace(id, x, y, z, dx, dy, dz): the client reads six numbers and turns the last three,
		-- a direction, into the facing (0xa099c0).
		local teleportAndFace = Locomotion.TeleportAndFace
		function nLocomotion.TeleportAndFace(id, x, y, z, dx, dy, dz)
			local object = get(id)
			if object then
				x, y, z = tonumber(x) or 0, tonumber(y) or 0, tonumber(z) or 0
				return teleportAndFace(object, vector(x, y, z), vector(tonumber(dx) or 0, tonumber(dy) or 0, tonumber(dz) or 0))
			end
		end

		-- Until the object's jump or slide lands. The client plays it from ObjectJump (JumpArc).
		function nThread.WaitForJumpComplete(id)
			local object = get(id)
			while object and object:IsJumping() do
				nThread.WaitForXSeconds(0.05)
			end
		end

		-- WaitForNearGoal(id, [distance, fraction, timeout, giveUpIfNotCloser]): until the object's walk
		-- comes within distance of its goal (true), or the object is gone or the timeout runs out
		-- (false), or another modifier took control (false). The server follows the walk the client makes.
		-- The fraction and the give-up flag are left out: a counted walk always gets closer.
		function nThread.WaitForNearGoal(id, distance, fraction, timeout, giveUpIfNotCloser)
			distance = math.max(tonumber(distance) or 0, 0)
			timeout = tonumber(timeout) or -1
			while true do
				nThread.WaitForXSeconds(0.05) -- First, so that one already there never stalls a loop
				local object = get(id)
				if not object or not ModifierApi.MayMove(object) then
					return false
				end
				if object:GetWalkDistanceLeft() <= distance then
					return true
				end
				if timeout > 0 then
					timeout = timeout - 0.05
					if timeout <= 0 then
						return false
					end
				end
			end
		end

		-- A move and the wait for it in one (0xa08fd0): true on arrival, false when the object or its
		-- target is gone, control is lost or the time is up. The facing test and the last flags are left out.
		-- With both there it always waits, if only for a step: ability_circle_target asks again at once.
		function nThread.MoveTowardObject(id, targetId, distance, _, _, timeout, isCharge)
			if not get(id) or not get(targetId) then
				return false
			end
			distance, timeout = tonumber(distance) or 0, tonumber(timeout) or 0
			local waited = 0
			while true do
				local object, target = get(id), get(targetId)
				local canGo = object and target and target:GetHealth() > 0
				if not canGo or nLocomotion.MoveToObject(id, targetId, distance, isCharge) == false then
					nThread.WaitForXSeconds(0.05)
					return false
				end
				if nThread.WaitForNearGoal(id, 0, 0, 0.25) then
					return true
				end
				waited = waited + 0.25
				if timeout > 0 and waited >= timeout then
					return false
				end
			end
		end

		-- Unlike the other moves this one waits until the object is there (0xa09fd0, wake test 0xa08740).
		-- Without the wait an enemy that flees stopped where it stood, as its script ends right after.
		local startMoveToPoint = nLocomotion.MoveToPointWithinRange
		function nLocomotion.MoveToPointWithinRange(id, x, y, z, distance, ...)
			if startMoveToPoint(id, x, y, z, tonumber(distance) or 0, ...) == false then
				return false
			end
			return nThread.WaitForNearGoal(id, 0)
		end

		-- The same for a place (0xa08ea0).
		nThread.MoveTowardPoint = nLocomotion.MoveToPointWithinRange

		function nGameObject.GetModifiedMoveSpeed(id)
			local object = get(id)
			return object and object:GetModifiedMovementSpeed() or 0
		end

		-- GetRecentDamage(id, cap, seconds, [includeAll]): what the object took in the last seconds,
		-- at most cap (RecentDamage).
		function nGameObject.GetRecentDamage(id, cap, seconds, includeAll)
			if not get(id) then
				return 0
			end
			return Game.GetRecentDamage(id, tonumber(cap) or 0, tonumber(seconds) or 0)
		end

		function nGameObject.SetNavCollision(id, collides)
			local object = get(id)
			if object then
				object:SetNavCollision(collides == true)
			end
		end

		-- The server has no physics bodies either. Creatures have no moving body in the client too,
		-- so IsDynamic is false and scripts skip the push they give loose props.
		nPhysics = nPhysics or {}
		function nPhysics.IsDynamic(id)
			return false
		end
		-- How far a beam gets before it meets a wall or the ground (0xa09830).
		function nPhysics.DistanceToTerrain(x, y, z, directionX, directionY, directionZ, reach)
			return Locomotion.DistanceToLevel(x, y, z, directionX, directionY, directionZ, reach)
		end

		-- Sends an object as it is now, a shot that was turned round (0xa00360).
		function nPhysics.ForceClientUpdate(id)
			local object = get(id)
			if object then
				object:SetPosition(object:GetPosition())
			end
		end

		-- IsInLineOfSight(id, target) or (id, x, y, z) (0xa09710).
		function nPhysics.IsInLineOfSight(id, target, y, z)
			local object = get(id)
			if not object then
				return false
			end
			if y then
				return Locomotion.IsInLineOfSight(object, nil, target, y, z)
			end
			return Locomotion.IsInLineOfSight(object, get(target), 0, 0, 0)
		end
		-- Whether an object is in the way (0xa00280, 0xa002a0). The death scripts take it off, and give it
		-- back to one that is revived; a wreck whose script does not stays solid.
		local function setInTheWay(id, isInTheWay)
			local object = get(id)
			if object then
				object:SetHasCollision(isInTheWay)
			end
		end
		function nPhysics.AddPhysicsForObject(id)
			setInTheWay(id, true)
		end
		function nPhysics.RemovePhysicsForObject(id)
			setInTheWay(id, false)
		end
		function nPhysics.SetObjectAsCollidable(id, collidable)
		end

		-- The height of the ground at a point (0xa0a790), or of the nearest walkable ground if there is none
		-- under it. Looked for from a little above, as the walking map's heights are half a metre off.
		function nLocomotion.GetTerrainHeight(x, y, z)
			x, y, z = tonumber(x) or 0, tonumber(y) or 0, tonumber(z) or 0
			local above, reach = 2, 50
			local fall = Locomotion.DistanceToLevel(x, y, z + above, 0, 0, -1, reach)
			if fall < reach then
				return z + above - fall
			end
			local _, _, height = Locomotion.ClosestGround(x, y, z)
			return height
		end

		-- FindGoodMeleePosition(agent, target): found, x, y, z. The spot touching the target on the
		-- agent's side (0xa0caf0). Approximate: when something stands there, the client tries round the
		-- target until a spot is free.
		function nLocomotion.FindGoodMeleePosition(agentId, targetId)
			local agent, target = get(agentId), get(targetId)
			if not agent or not target then
				return false, 0, 0, 0
			end

			local from, to = agent:GetPosition(), target:GetPosition()
			local dx, dy = from.x - to.x, from.y - to.y
			local length = math.sqrt(dx * dx + dy * dy)
			if length < 0.001 then
				local facing = target:GetFacing()
				dx, dy, length = facing.x, facing.y, math.sqrt(facing.x * facing.x + facing.y * facing.y)
				if length < 0.001 then
					dx, dy, length = 0, 1, 1
				end
			end

			local reach = agent:GetBodyRadius() + target:GetBodyRadius()
			return true, Locomotion.ClosestGroundFor(agent, to.x + dx / length * reach, to.y + dy / length * reach, to.z)
		end

		-- How far an agent can go in a direction before the ground ends (0xa0a6e0).
		function nLocomotion.DistanceToObstacle(agentId, x, y, z)
			local agent, farthest = get(agentId), 1000
			return agent and Locomotion.DistanceAhead(agent, (tonumber(x) or 0) * farthest, (tonumber(y) or 0) * farthest, (tonumber(z) or 0) * farthest) or 0
		end

		-- Whether an agent can get to a point (Chrono Blink, Blitz's strike, fleeing).
		function nLocomotion.IsPositionReachable(agentId, x, y, z)
			local agent = get(agentId)
			return agent ~= nil and Locomotion.IsReachable(agent, tonumber(x) or 0, tonumber(y) or 0, tonumber(z) or 0)
		end
		function nLocomotion.IsPositionReachableExact(agentId, x, y, z)
			local agent = get(agentId)
			return agent ~= nil and Locomotion.IsReachableExact(agent, tonumber(x) or 0, tonumber(y) or 0, tonumber(z) or 0)
		end

		-- FindBallRollPosition(agent, x, y, z): found, x, y, z. The last spot toward the point that the
		-- agent can get to.
		function nLocomotion.FindBallRollPosition(agentId, x, y, z)
			local agent = get(agentId)
			if not agent then
				return false, 0, 0, 0
			end
			return true, Locomotion.RollTo(agent, tonumber(x) or 0, tonumber(y) or 0, tonumber(z) or 0)
		end

		-- The closest walkable point to a point, as three numbers (global.lua's random point, the
		-- Lightning Tempest, charges, flee).
		function nLocomotion.GetClosestPositionFromPoint(x, y, z)
			return Locomotion.ClosestGround(tonumber(x) or 0, tonumber(y) or 0, tonumber(z) or 0)
		end

		-- The same for the agent's size.
		function nLocomotion.GetClosestPosition(agentId, x, y, z)
			local agent = get(agentId)
			if not agent then
				return nLocomotion.GetClosestPositionFromPoint(x, y, z)
			end
			return Locomotion.ClosestGroundFor(agent, tonumber(x) or 0, tonumber(y) or 0, tonumber(z) or 0)
		end

		-- The closest point the agent can walk to (the Beast's OwnerUnreachable condition).
		function nLocomotion.GetClosestReachablePosition(agentId, x, y, z)
			local agent = get(agentId)
			if agent then
				return Locomotion.ClosestReachable(agent, tonumber(x) or 0, tonumber(y) or 0, tonumber(z) or 0)
			end
		end
	)lua";
}

// Game
namespace Game {
	void Lua::SetGapLogPath(const std::string& path) {
		mGapLogPath = path;
	}

	void Lua::SetTracePath(const std::string& path) {
		mTracePath = path;
	}

	void Lua::Trace(const std::string& line) {
		constexpr std::streamoff mostTrace = 50 * 1024 * 1024;
		if (Config::GetBool(CONFIG_LIVE_LOG)) {
			if (!mTrace.is_open()) {
				mTrace.open(mTracePath, std::ios::app);
			}
			mTrace << GetGame().GetTime() << " " << line << std::endl;
			if (mTrace.tellp() > mostTrace) {
				// The part before stays beside it, so the file never has more than twice that
				mTrace.close();
				std::error_code error;
				std::filesystem::rename(mTracePath, "earlier-" + mTracePath, error);
				mTrace.open(mTracePath, std::ios::trunc);
			}
		}
		if (mTraceObserver) {
			mTraceObserver(line);
		}
	}

	void Lua::SetTraceObserver(std::function<void(const std::string&)> observer) {
		mTraceObserver = std::move(observer);
	}

	void Lua::RegisterGameScriptApi() {
		sol::table gameAbility = mState["nAbility"];

		gameAbility["RegisterAbility"] = [this](sol::this_state L, const std::string& name, sol::table ability) {
			if (auto [it, inserted] = mAbilities.try_emplace(utils::hash_id(name)); inserted) {
				ability["id"] = it->first;
				it->second = std::make_shared<Ability>(*this, std::move(ability), name, it->first);
			}
		};

		// Scripts pass either a name or an id that is already hashed.
		const auto preload = [](sol::object asset, sol::variadic_args) -> uint32_t {
			return asset.is<uint32_t>() ? asset.as<uint32_t>() : utils::hash_id(asset.as<std::string>());
		};
		gameAbility["PreloadAnimation"] = preload;
		gameAbility["PreloadAsset"] = preload;
		gameAbility["PreloadModifier"] = preload;

		// Scripts keep an asset as an id and hand it back to the engine.
		sol::table util = mState["nUtil"];
		util["GetAsset"] = preload;

		// The AI's conditions (ConditionRegistry). The client finds the agent from the id GetProperty
		// gets, and reads the gambit it is checking; here that is the condition running now.
		sol::table condition = mState.create_named_table("nCondition");
		condition["RegisterCondition"] = [this](const std::string& name, sol::table definition) {
			mConditions->Register(name, std::move(definition));
		};
		condition["GetProperty"] = [this](sol::this_state L, sol::object, const std::string& name) -> sol::object {
			const auto* property = mConditions->GetProperty(name);
			if (!property) {
				return sol::lua_nil;
			}
			return std::visit([L](const auto& value) -> sol::object {
				using T = std::decay_t<decltype(value)>;
				if constexpr (std::is_same_v<T, std::monostate>) {
					return sol::lua_nil;
				} else {
					return sol::make_object(L, value);
				}
			}, property->value);
		};

		// The AI's aggro list (AI::GetAggroList). The client reads the agent's list (0x2b0 + 0x228);
		// an object with no AI has none, so its best target is 0 (0xa00d80).
		const auto aggroList = [this](uint32_t agentId) -> std::vector<uint32_t> {
			const auto object = GetGame().GetObjectManager().Get(agentId);
			const auto* ai = object ? object->GetAI() : nullptr;
			return ai ? ai->GetAggroList() : std::vector<uint32_t> {};
		};
		sol::table agent = mState.create_named_table("nAgent");
		agent["GetBestTarget"] = [aggroList](uint32_t agentId) {
			const auto ids = aggroList(agentId);
			return ids.empty() ? 0u : ids.front();
		};
		agent["HasTargetsOnAggroList"] = [aggroList](uint32_t agentId) {
			return !aggroList(agentId).empty();
		};
		agent["GetTargetsOnAggroList"] = [aggroList](uint32_t agentId) {
			return sol::as_table(aggroList(agentId));
		};
		agent["HasAbilityWithDescriptor"] = [this](uint32_t agentId, uint32_t descriptors) {
			const auto object = GetGame().GetObjectManager().Get(agentId);
			const auto* ai = object ? object->GetAI() : nullptr;
			return ai && ai->HasAbilityWith(static_cast<Descriptors>(descriptors));
		};
		agent["IsStimulusActive"] = [this](uint32_t agentId, uint32_t flags) {
			const auto object = GetGame().GetObjectManager().Get(agentId);
			const auto* ai = object ? object->GetAI() : nullptr;
			return ai && ai->HasStimulus(flags);
		};
		agent["InPerceptionCircle"] = [this](uint32_t agentId, float x, float y, float z, sol::optional<float> radius) {
			const auto object = GetGame().GetObjectManager().Get(agentId);
			const auto* ai = object ? object->GetAI() : nullptr;
			return ai && ai->InPerceptionCircle(glm::vec3(x, y, z), radius.value_or(0.f));
		};

		// The agent whose behavior runs on this thread, else 0 (0xa00390).
		sol::table behaviorTree = mState.create_named_table("nBehaviorTree");
		behaviorTree["GetMyObjectID"] = [this](sol::this_state L) -> uint32_t {
			const auto* thread = GetThread(L);
			if (!thread) {
				return 0;
			}
			const sol::object agent = thread->get_value(BehaviorRunner::agentKey);
			return agent.get_type() == sol::type::number ? agent.as<uint32_t>() : 0;
		};

		sol::table director = mState.create_named_table("nGameDirector");
		director["IsHordeActive"] = [this] { return GetGame().IsHordeActive(); };
		director["GetKillPercent"] = [this] { return GetGame().GetEnemySpawner().GetKillShare(); };
		// The portals of Scaldron's boss (0xa059b0, 0xa05a30).
		const auto spawnAt = [this](EnemySpawner::Rank rank) {
			return [this, rank](uint32_t portal, uint32_t list, sol::optional<bool> isAngry) -> uint32_t {
				const auto object = GetGame().GetObjectManager().Get(portal);
				return object ? GetGame().GetEnemySpawner().SpawnFromList(list, rank, object->GetPosition(), isAngry.value_or(false)) : 0;
			};
		};
		director["ActivateMinionSpawn"] = spawnAt(EnemySpawner::Rank::Minion);
		director["ActivateLieutenantSpawn"] = spawnAt(EnemySpawner::Rank::Special);
		director["ActivateHordeSpawn"] = [this](uint32_t trigger) { GetGame().GetEncounters().StartSpawn(trigger); };
		director["SetBossId"] = [this](sol::optional<uint32_t> boss) { GetGame().GetEncounters().SetBoss(boss.value_or(0)); };

		sol::table objective = mState.create_named_table("nObjective");
		objective["RegisterObjective"] = [this](const std::string& name, sol::table definition) {
			mObjectiveScripts.Register(name, std::move(definition));
		};
		mState["nObjectManager"]["GetNumInteractableObjects"] = [this](sol::optional<uint32_t> ability) {
			return GetGame().GetObjectManager().CountInteractables(ability ? std::optional(*ability) : std::nullopt);
		};
		objective["GetRegisteredDestructibles"] = [this] { return GetGame().GetObjectManager().CountOfType(NpcType::Destructible); };
		objective["SetObjectiveIntDataFromSPID"] = [this](uint32_t id, uint8_t player, uint32_t index, double value,
			sol::optional<bool> sendUpdate, sol::optional<bool> showNotification) {
			// Single precision, like the game's Lua: 0.95 * 100 is 95 there, and 94.99 in double.
			GetGame().GetObjectives().SetNumber(id, player, index, static_cast<uint32_t>(static_cast<float>(value)), sendUpdate.value_or(false), showNotification.value_or(false));
		};
		objective["SendObjectiveEvent"] = [this](sol::table event) {
			ObjectiveEvent sent { static_cast<ObjectiveEventType>(event.get<uint32_t>("type")) };
			const sol::table data = event["data"];
			for (size_t slot = 0; slot < sent.data.size(); ++slot) {
				sent.data[slot] = data.get_or(slot, 0.0);
			}
			GetGame().GetObjectives().Send(sent);
		};

		sol::table simulator = mState.create_named_table("nGameSimulator");
		// World and planet, as in 2-3 (0x9bd520).
		constexpr uint32_t planetsPerWorld = 4;
		simulator["GetMajorDifficulty"] = [this] { return (std::max(GetGame().GetChainData().GetLevelIndex(), 1u) - 1) / planetsPerWorld + 1; };
		simulator["GetMinorDifficulty"] = [this] { return (std::max(GetGame().GetChainData().GetLevelIndex(), 1u) - 1) % planetsPerWorld + 1; };
		// True when an item was picked up before, and on every level but 1-1: the voice speaks once (0xa05de0).
		simulator["SetFirstLootPickedUp"] = [this] { return GetGame().GetRewardDrops().SetFirstItemTaken(); };
		simulator["GetHealthMultiplier"] = [this] { return GetGame().GetHealthMultiplier(); };
		simulator["GetGameTime"] = [this]() {
			return GetGame().GetTime() / 1000.0;
		};
		simulator["GetGameObjectiveCompletionTime"] = [this] { return GetGame().GetCompletionTime() / 1000.0; };
		simulator["IsGameSidekicking"] = [] { return false; }; // Playing below one's level with a friend
		// A chain is the campaign, as opposed to the arena, and immunities only count in one.
		simulator["IsChainGame"] = [] {
			return true;
		};
		simulator["StartCinematic"] = [this](float seconds, float x, float y, float z, float radius) {
			GetGame().StartCinematic(seconds, { x, y, z }, radius);
		};
		mState["nGameObject"]["SetGravityForce"] = [this](uint32_t object, float radius, float force, float forceForMover) {
			GetGame().GetGravityFields().Set(object, { radius, force, forceForMover });
		};

		// Scripts run both in the client and here, and take the server's branch on false.
		sol::table scenarioManager = mState.create_named_table("nScenarioManager");
		scenarioManager["GetIsClient"] = [] {
			return false;
		};

		sol::table bitOperations = mState.create_named_table("nBit");
		bitOperations["Or"] = [](sol::variadic_args values) {
			uint32_t result = 0;
			for (uint32_t value : values) {
				result |= value;
			}
			return result;
		};
		bitOperations["And"] = [](sol::variadic_args values) {
			uint32_t result = 0xFFFFFFFF;
			for (uint32_t value : values) {
				result &= value;
			}
			return result;
		};

		mState["ReadGameScript"] = [](const std::string& path) {
			return ScriptSource::Read(path);
		};
		mState["FindGameFile"] = [](const std::string& path) -> sol::optional<std::string> {
			const auto found = GameFile::Find(path);
			if (found.empty()) {
				return sol::nullopt;
			}
			return found.string();
		};

		// In C++ because Lua's own formatting cannot hold a hash this large on Windows.
		mState["HashedScriptName"] = [](const std::string& name) {
			return std::format("0x{:08X}", utils::hash_id(name));
		};

		// Bound functions must capture only what needs no destructor, such as this. sol2 names a
		// function's cleanup after its lambda type, and GCC gives lambdas with the same parameters the
		// same name, so one lambda's cleanup may run on another.
		mGapLog = std::make_unique<std::ofstream>(mGapLogPath, std::ios::app);
		mScriptGaps = std::make_unique<ScriptGaps>(*mGapLog);
		sol::table scriptGaps = mState.create_named_table("ScriptGaps");
		scriptGaps["Record"] = [this](const std::string& name) {
			mScriptGaps->Record(name);
		};

		// The cast's agent hears the events sent to it while it runs (see AbilityEventDelivery).
		mState["WatchCastEnd"] = [this](sol::this_state L, sol::table context, uint32_t agent) {
			if (auto thread = GetThread(L)) {
				thread->mCastContext = sol::main_table(context);
				mRunningCasts.Add(agent, thread);
			}
		};

		mState["ScriptTrace"] = [this](const std::string& line) {
			Trace(line);
		};

		sol::table modifierEngine = mState.create_named_table("ModifierEngine");
		modifierEngine["AttributeFromScript"] = [](uint8_t attribute) {
			return AttributeFromScript(attribute);
		};
		modifierEngine["SendEvent"] = [this](uint32_t agent, uint32_t eventType) {
			GetGame().SendAbilityEvent(agent, AbilityEvent(static_cast<AbilityEventType>(eventType)));
		};
		modifierEngine["Request"] = [this](sol::table context, sol::table settings, uint32_t agent, uint32_t initiator) {
			ModifierSpec spec;
			spec.guid = settings["guid"];
			spec.maxStackCount = static_cast<uint32_t>(settings.get<double>("maxStackCount"));
			spec.activation = static_cast<ActivationType>(settings.get<uint8_t>("activation"));
			spec.deactivation = static_cast<DeactivationType>(settings.get<uint8_t>("deactivation"));
			spec.bound = settings["bound"];
			spec.priority = static_cast<int32_t>(settings.get<double>("priority"));
			spec.requiresAgent = settings["requiresAgent"];
			spec.endsOnInterrupt = settings["endsOnInterrupt"];
			spec.finishesOnDeath = settings["finishesOnDeath"];

			const auto& objects = GetGame().GetObjectManager();
			const auto target = objects.Get(agent);
			const auto source = objects.Get(initiator);

			// What the target keeps off (0x9e16c0): anything while it rejects modifiers, every debuff, or with some luck a slow or a root.
			if (target) {
				const bool isRejected = settings.get<bool>("isRejectable") && target->GetAttributeValue(AttributeType::RejectModifier) > 0;
				const bool isKeptOff = settings.get<bool>("isDebuff") && target->GetAttributeValue(AttributeType::ImmuneToDebuffs) > 0;
				const bool isShrugged = settings.get<bool>("isSlowOrRoot") &&
					utils::random::get<float>(0.f, 1.f) < target->GetAttributeValue(AttributeType::Surefooted);
				if (isRejected || isKeptOff || isShrugged) {
					Trace(std::format("MODIFIER kept off guid={} agent={}", spec.guid, agent));
					return 0u;
				}
			}

			if (settings.get<bool>("isDebuff")) {
				spec.control = ControlKindOf(static_cast<uint32_t>(context.get<double>("debuffDescriptors")));
			}

			ModifierDurationRules rules;
			rules.isBuff = settings["isBuff"];
			rules.isDebuff = settings["isDebuff"];
			rules.isDoT = settings["isDoT"];
			rules.isCrowdControl = settings["isCrowdControl"];
			rules.buffIncrease = source ? source->GetAttributeValue(AttributeType::BuffDuration) : 0.f;
			rules.debuffIncrease = source ? source->GetAttributeValue(AttributeType::DebuffDurationIncrease) : 0.f;
			rules.debuffReduction = target ? target->GetAttributeValue(AttributeType::DebuffDuration) : 0.f;
			rules.dotReduction = target ? target->GetAttributeValue(AttributeType::DoTDurationDecrease) : 0.f;
			rules.crowdControlReduction = target ? target->GetAttributeValue(AttributeType::CrowdControlDurationDecrease) : 0.f;

			return GetGame().GetModifiers().Request(spec, rules, settings.get<float>("seconds"), agent, initiator, std::move(context));
		};
		// Scripts turn percentages into ratings with this, so it follows the level being played.
		sol::table tuning = mState["nTuning"];
		tuning["DefenseRatingPerPercent"] = [this]() {
			return DifficultyTuning::Game().GetRatingConversion(GetGame().GetChainData().GetLevelIndex());
		};
		tuning["DodgePercentCap"] = [] { return MagicNumbers::Game().dodgePercentCap; };
		tuning["ResistPercentCap"] = [] { return MagicNumbers::Game().resistPercentCap; };

		modifierEngine["AdoptThread"] = [this](sol::this_state L, uint32_t id) {
			const auto thread = GetThread(L);
			return thread && GetGame().GetModifiers().AdoptThread(id, TrackThread(thread));
		};
		modifierEngine["GetContext"] = [this](sol::this_state L, uint32_t id) {
			return GetGame().GetModifiers().GetContext(id, L);
		};
		modifierEngine["GetStackCount"] = [this](uint32_t id) {
			const auto instance = GetGame().GetModifiers().GetManager().Get(id);
			return instance ? instance->stackCount : 0;
		};
		modifierEngine["SetStackCount"] = [this](uint32_t id, uint32_t count) {
			GetGame().GetModifiers().SetStackCount(id, count);
		};
		modifierEngine["ResetDuration"] = [this](uint32_t id) {
			GetGame().GetModifiers().ResetDuration(id);
		};
		modifierEngine["GetStart"] = [this](uint32_t id) {
			const auto* const instance = GetGame().GetModifiers().GetManager().Get(id);
			return instance ? static_cast<double>(instance->startMs) : 0.0;
		};
		modifierEngine["GetRemainingSeconds"] = [this](uint32_t id) {
			return GetGame().GetModifiers().GetManager().GetRemainingMs(id, GetGame().GetTime()) / 1000.0;
		};
		modifierEngine["End"] = [this](uint32_t id) {
			GetGame().GetModifiers().End(id);
		};
		modifierEngine["Bind"] = [this](uint32_t id) {
			GetGame().GetModifiers().Bind(id);
		};
		modifierEngine["LetGo"] = [this](uint32_t id) {
			GetGame().GetModifiers().LetGo(id);
		};
		modifierEngine["Controls"] = [this](uint32_t id, const Object& agent) {
			return !agent.HasAgentBlackboardData() || GetGame().GetModifiers().GetManager().GetController(agent.GetId()) == id;
		};
		modifierEngine["GetFirst"] = [this](uint32_t agent, uint32_t guid) -> uint32_t {
			const auto instance = GetGame().GetModifiers().GetManager().FindFirst(agent, guid);
			return instance ? instance->id : 0;
		};
		modifierEngine["GetAll"] = [this](uint32_t agent) {
			return sol::as_table(GetGame().GetModifiers().GetManager().GetAll(agent));
		};
		modifierEngine["AddAttributeChange"] = [this](uint32_t object, uint8_t attribute, float value, uint8_t op, uint32_t id) {
			return GetGame().GetModifiers().AddAttributeChange(object, AttributeFromScript(attribute), value, static_cast<AttributeOp>(op), id);
		};
		modifierEngine["RemoveAttributeChange"] = [this](uint32_t object, uint32_t handle, uint32_t id) {
			GetGame().GetModifiers().RemoveAttributeChange(object, handle, id);
		};

		mState["kSimStepSeconds"] = SimStep::Seconds;
		LoadBuffer(setupApi);
		LoadBuffer(castApi);
		LoadBuffer(objectApi);
		LoadBuffer(modifierApi);
		LoadBuffer(objectiveApi);
		LoadBuffer(vectorApi);
		LoadBuffer(watchApi);
		LoadBuffer(scriptCorrections);
		LoadBuffer(scriptBalance);
		for (const auto* const script : { scriptVariants, scriptVariantsBio, scriptVariantsCyber, scriptVariantsNecro, scriptVariantsPlasma, scriptVariantsQuantum }) {
			LoadBuffer(script);
		}
	}
}
