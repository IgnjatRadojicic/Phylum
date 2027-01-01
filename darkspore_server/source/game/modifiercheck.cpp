
// Include
#include "modifiercheck.h"

#include "actionevents.h"
#include "behaviorrunner.h"
#include "damageevents.h"
#include "instance.h"
#include "level.h"
#include "lua.h"
#include "modifiersystem.h"
#include "object.h"
#include "objectmanager.h"
#include "locomotion.h"
#include "passivemodifiers.h"
#include "scripttriggervolumes.h"

#include "sporenet/user.h"

#include "utils/functions.h"
#include "variantcheck.h"

#include <format>
#include <algorithm>
#include <set>
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {
	// Requests run in a thread, as they do when an ability asks for a modifier.
	constexpr const char* helpers = R"lua(
		function ModifierCheckRequest(agent, initiator, guid, rank, result)
			nThread.Create(initiator, function()
				result.id = nModifier.RequestModifier(agent, initiator, guid, nil, rank)
			end)
		end

		-- A modifier for the checks: its deactivate does what real ones do.
		ModifierCheckHelper = { objects = {}, stops = 0 }
		nModifier.RegisterModifier("ModifierCheckHelper", {
			activationType = nActivationType.Unique,
			deactivate = function()
				local helper = ModifierCheckHelper
				helper.stops = helper.stops + 1
				for _, id in ipairs(helper.objects) do
					nGameObject.MarkForDelete(id)
				end
				helper.objects = {}
				if helper.requestAgain and helper.stops < 5 then
					nModifier.RequestModifier(helper.requestAgain, helper.requestAgain, nUtil.SPID("ModifierCheckHelper"))
				end
			end
		})

		-- Runs after the helper's deactivate has marked its object, and looks back at the first object.
		nModifier.RegisterModifier("ModifierCheckWitness", {
			activationType = nActivationType.Unique,
			deactivate = function()
				ModifierCheckHelper.sawFirst = nObjectManager.IsValidObject(ModifierCheckHelper.first)
			end
		})

		function ModifierCheckWitnessGuid()
			return nUtil.SPID("ModifierCheckWitness")
		end

		-- Reads a property of its own request, as modifier_pushpullboss does.
		nModifier.RegisterModifier("ModifierCheckProperty", {
			CanUseModifier = function()
				ModifierCheckHelper.sawProperty = nModifier.GetFloatProperty(nil, 0)
				return true
			end
		})

		function ModifierCheckPropertyRequest(agent, result)
			nThread.Create(agent, function()
				local caller = { instanceId = 0 }
				CastContext.Set(caller)
				nModifier.RequestModifier(agent, agent, nUtil.SPID("ModifierCheckProperty"), nil, 1, 7)
				result.restored = CastContext.Get() == caller
			end)
		end

		-- As an ability of this rank whose script passes no rank on.
		function ModifierCheckRequestFromRank(agent, guid, rank)
			nThread.Create(agent, function()
				CastContext.Set({ instanceId = 0, rank = rank })
				nModifier.RequestModifier(agent, agent, guid)
			end)
		end

		function ModifierCheckHit(agent)
			nThread.Create(agent, function()
				nGameObject.TakeDamage(nil, agent, { 10, 10 })
			end)
		end

		-- Not in a thread, where coroutine.running gives nil.
		function ModifierCheckPropertyRequestOnMain(agent)
			nModifier.RequestModifier(agent, agent, nUtil.SPID("ModifierCheckProperty"), nil, 1, 8)
		end

		-- Abilities for the checks, set up the way scripts with no template do it.
		ModifierCheckCast = { casts = 0, stopped = 0 }
		local waits = {}
		nAbility.RegisterAbility("ModifierCheckWaits", waits)
		waits[nAbilityFns.Tick] = function()
			ModifierCheckCast.casts = ModifierCheckCast.casts + 1
			nThread.WaitForXSeconds(0.05)
		end

		local fails = {}
		nAbility.RegisterAbility("ModifierCheckFails", fails)
		fails[nAbilityFns.Tick] = function()
			error("this ability fails on purpose")
		end
		fails[nAbilityFns.Deactivate] = function()
			ModifierCheckCast.stopped = nAbility.GetAgentID()
		end

		-- A cast that stealths its own caster, as ShadowRavagerSupport does before its first wait.
		local stealthCast = {}
		nAbility.RegisterAbility("ModifierCheckStealthCast", stealthCast)
		stealthCast[nAbilityFns.Tick] = function()
			local agent = nAbility.GetAgentID()
			nModifier.RequestModifier(agent, agent, nUtil.SPID("StealthModifier"))
			nThread.WaitForXSeconds(100)
		end

		-- A cast that raises a stat only for its own snapshot, as the life drains do.
		ModifierCheckSnapshots = {}
		local drains = {}
		nAbility.RegisterAbility("ModifierCheckDrains", drains)
		drains[nAbilityFns.Tick] = function()
			local agent = nAbility.GetAgentID()
			local function stolen()
				return nAttribute.GetAttributeValue_FromSnapshot(nAbility.GetAgentAttributeSnapshot(), nAttributeType.LifeSteal)
			end
			local raised = nAttribute.AddAttributeModifier(agent, nAttributeType.LifeSteal, 1)
			ModifierCheckSnapshots.begun = stolen()
			nAbility.RetakeAgentSnapshot()
			nAttribute.RemoveAttributeModifier(agent, raised)
			ModifierCheckSnapshots.retaken = stolen()
			ModifierCheckSnapshots.agent = nAttribute.GetAttributeValue(agent, nAttributeType.LifeSteal)
		end

		-- A cast that raises a stat for as long as it runs, as charges and channels do.
		ModifierCheckCancel = {}
		local cancelled = {}
		nAbility.RegisterAbility("ModifierCheckCancelled", cancelled)
		cancelled[nAbilityFns.Activate] = function()
			nThreadData.CreatePrivateTable().boost = nAttribute.AddAttributeModifier(nAbility.GetAgentID(), nAttributeType.Strength, 5)
		end
		cancelled[nAbilityFns.Tick] = function()
			nThread.WaitForXSeconds(100)
		end
		cancelled[nAbilityFns.Deactivate] = function()
			nAttribute.RemoveAttributeModifier(nAbility.GetAgentID(), nThreadData.GetPrivateTable().boost)
			ModifierCheckCancel.ended = true
		end

		-- The same, starting a thread that ends at once before its first wait, as the missile
		-- tempest starts its launches.
		local withChild = {}
		nAbility.RegisterAbility("ModifierCheckCancelledWithChild", withChild)
		withChild[nAbilityFns.Activate] = cancelled[nAbilityFns.Activate]
		withChild[nAbilityFns.Deactivate] = cancelled[nAbilityFns.Deactivate]
		withChild[nAbilityFns.Tick] = function()
			nThread.Create(nAbility.GetAgentID(), function() end)
			nThread.WaitForXSeconds(100)
		end

		-- A cast that leaves its change to the engine and whose Deactivate dies.
		local deactivateFails = {}
		nAbility.RegisterAbility("ModifierCheckDeactivateFails", deactivateFails)
		deactivateFails[nAbilityFns.Activate] = function()
			nAttribute.AddAttributeModifier(nAbility.GetAgentID(), nAttributeType.Strength, 5)
		end
		deactivateFails[nAbilityFns.Tick] = cancelled[nAbilityFns.Tick]
		deactivateFails[nAbilityFns.Deactivate] = function()
			error("this deactivate fails on purpose")
		end

		-- A modifier whose script dies at start. It has no duration, so only the failure can end it.
		ModifierCheckBroken = { stops = 0 }
		nModifier.RegisterModifier("ModifierCheckBroken", {
			activationType = nActivationType.Unique,
			activate = function()
				error("this modifier fails on purpose")
			end,
			deactivate = function()
				ModifierCheckBroken.stops = ModifierCheckBroken.stops + 1
			end
		})

		-- Two threads one after the other: the second usually gets the first one's pooled
		-- Lua thread, and must not find the first one's cast.
		function ModifierCheckStaleCast(object, result)
			nThread.Create(object, function()
				result.first = coroutine.running()
				CastContext.Set({ stale = true })
			end)
			nThread.Create(object, function()
				result.reused = coroutine.running() == result.first
				result.stale = CastContext.Get() ~= nil
			end)
		end

		-- A behavior that picks a number in its first step and reads it in the others, as Wander does.
		ModifierCheckBehavior = {
			function() nThreadData.SetInt(5, 42) end,
			function()
				ModifierCheckBehavior.ticked = nThreadData.GetInt(5)
				coroutine.yield()
			end,
			function() ModifierCheckBehavior.left = nThreadData.GetInt(5) end
		}

		-- An ability that ends at once, so its thread goes straight back to the pool.
		local finishes = {}
		nAbility.RegisterAbility("ModifierCheckFinishes", finishes)
		finishes[nAbilityFns.Tick] = function()
			ModifierCheckCast.finishedOn = coroutine.running()
		end

		-- Runs after that cast, usually on the same pooled thread, which must have the plain globals again.
		function ModifierCheckThreadGlobals(object, result)
			nThread.Create(object, function()
				result.reused = coroutine.running() == ModifierCheckCast.finishedOn
				result.plain = getfenv(0) == _G
			end)
		end

		-- Starts a thread that runs forever, as modifier_cryosboss_passive's spawner does.
		ModifierCheckParent = { ticks = 0 }
		nModifier.RegisterModifier("ModifierCheckParent", {
			activationType = nActivationType.Unique,
			activate = function()
				nThread.CreateThreadForObject(nAbility.GetAgentID(), function()
					while true do
						ModifierCheckParent.ticks = ModifierCheckParent.ticks + 1
						nThread.WaitForXSeconds(0.02)
					end
				end)
			end
		})

		function ModifierCheckParentGuid()
			return nUtil.SPID("ModifierCheckParent")
		end

		-- Writes down every damage event it is given.
		ModifierCheckListener = { heard = {} }
		nModifier.RegisterModifier("ModifierCheckListener", {
			activationType = nActivationType.Unique,
			handledEvents = nBit.Or(nAbilityEventFlags.TookDamage, nAbilityEventFlags.DealtDamage),
			[nAbilityFns.HandleEvent] = function(event)
				local heard = ModifierCheckListener.heard
				heard[#heard + 1] = {
					type = nAbility.GetAbilityEventType(event),
					other = nAbility.GetAbilityEventGUIDData(event, 1),
					amount = nAbility.GetAbilityEventFloatData(event, 2)
				}
				return true
			end
		})

		function ModifierCheckListenerGuid()
			return nUtil.SPID("ModifierCheckListener")
		end

		function ModifierCheckHeard(index, field)
			local entry = ModifierCheckListener.heard[index]
			return entry and entry[field] or 0
		end
	)lua" R"lua(
		-- A cast and a modifier that hear InterruptModifier and answer what ModifierCheckEvents.answer
		-- holds: nil keeps them running, false ends them. order shows who heard it first.
		ModifierCheckEvents = { order = "", castEnded = 0, modifierEnded = 0 }
		local interrupt = nAbilityEventFlags.InterruptModifier
		local listens = { handledEvents = interrupt }
		nAbility.RegisterAbility("ModifierCheckListensCast", listens)
		listens[nAbilityFns.Tick] = function()
			nThread.WaitForXSeconds(100)
		end
		listens[nAbilityFns.HandleEvent] = function(event)
			ModifierCheckEvents.order = ModifierCheckEvents.order .. "c"
			return ModifierCheckEvents.answer
		end
		listens[nAbilityFns.Deactivate] = function()
			ModifierCheckEvents.castEnded = ModifierCheckEvents.castEnded + 1
		end

		nModifier.RegisterModifier("ModifierCheckListensModifier", {
			activationType = nActivationType.Unique,
			handledEvents = interrupt,
			[nAbilityFns.HandleEvent] = function(event)
				ModifierCheckEvents.order = ModifierCheckEvents.order .. "m"
				return ModifierCheckEvents.answer
			end,
			deactivate = function()
				ModifierCheckEvents.modifierEnded = ModifierCheckEvents.modifierEnded + 1
			end
		})

		function ModifierCheckListensModifierGuid()
			return nUtil.SPID("ModifierCheckListensModifier")
		end

		-- Ends on BreakRoot, as nModifier_Root_Template's handleEvent answers. The game's roots never
		-- do: each sets a numbered HandleEvent that calls handleEvent and drops its answer.
		nModifier.RegisterModifier("ModifierCheckBreaksOnTeleport", {
			activationType = nActivationType.Unique,
			handledEvents = nAbilityEventFlags.BreakRoot,
			[nAbilityFns.HandleEvent] = function(event)
				return nAbility.GetAbilityEventType(event) ~= nAbilityEventFlags.BreakRoot
			end
		})

		-- A channel set up as Sleeping Cloud's (nAbility_SleepingCloud): it needs its agent and ends
		-- on the agent's next action.
		ModifierCheckChannel = { ended = 0 }
		local channel = { channelled = true, requiresAgent = true, handledEvents = nAbilityEventFlags.StartedNewAction }
		nAbility.RegisterAbility("ModifierCheckChannel", channel)
		channel[nAbilityFns.Tick] = function()
			nThread.WaitForXSeconds(100)
		end
		channel[nAbilityFns.HandleEvent] = function(event)
			return nAbility.GetAbilityEventType(event) ~= nAbilityEventFlags.StartedNewAction
		end
		channel[nAbilityFns.Deactivate] = function()
			ModifierCheckChannel.ended = ModifierCheckChannel.ended + 1
		end

		-- Ends when its agent loses the modifier it watches, as Stealth Attack (nAbility_StealthAttack)
		-- ends when its stealth goes. watched is set by the check; heard counts the other GUIDs.
		ModifierCheckWatcher = { ended = 0, heard = 0 }
		local watcher = { handledEvents = nAbilityEventFlags.LostModifierOfType }
		nAbility.RegisterAbility("ModifierCheckWatcher", watcher)
		watcher[nAbilityFns.Tick] = function()
			nThread.WaitForXSeconds(100)
		end
		watcher[nAbilityFns.HandleEvent] = function(event)
			ModifierCheckWatcher.heard = ModifierCheckWatcher.heard + 1
			return nAbility.GetAbilityEventGUIDData(event, 1) ~= ModifierCheckWatcher.watched
		end
		watcher[nAbilityFns.Deactivate] = function()
			ModifierCheckWatcher.ended = ModifierCheckWatcher.ended + 1
		end

		function ModifierCheckBreaksOnTeleportGuid()
			return nUtil.SPID("ModifierCheckBreaksOnTeleport")
		end

		-- Sends the event to its own agent and ends itself on it, as a cast that breaks its own
		-- root would if it handled BreakRoot: it is running then, so it ends at its next wait.
		local selfSend = { handledEvents = interrupt }
		nAbility.RegisterAbility("ModifierCheckSendsToItself", selfSend)
		selfSend[nAbilityFns.Tick] = function()
			nAbility.SendAbilityEvent(nAbility.CreateAbilityEvent(interrupt), nAbility.GetAgentID())
			ModifierCheckEvents.afterSend = true
			nThread.WaitForXSeconds(100)
			ModifierCheckEvents.resumed = true
		end
		selfSend[nAbilityFns.HandleEvent] = function()
			return false
		end
		selfSend[nAbilityFns.Deactivate] = function()
			ModifierCheckEvents.selfEnded = true
		end

		-- Lets its agent go before it is done, as an obelisk does before it drops its loot.
		local letsGo = {}
		nAbility.RegisterAbility("ModifierCheckLetsGo", letsGo)
		letsGo[nAbilityFns.Tick] = function()
			nThread.WaitForXSeconds(0.1)
			nAbility.ReleaseAgent(nAbility.GetAgentID())
			nThread.WaitForXSeconds(0.2)
			ModifierCheckEvents.wentOn = (ModifierCheckEvents.wentOn or 0) + 1
		end

		-- Reads where it was cast only after a wait, as Quantum Blink does after its wind-up.
		local readsLater = {}
		nAbility.RegisterAbility("ModifierCheckReadsTargetLater", readsLater)
		readsLater[nAbilityFns.Tick] = function()
			nThread.WaitForXSeconds(0.05)
			ModifierCheckEvents.targetX, ModifierCheckEvents.targetY, ModifierCheckEvents.targetZ = nAbility.GetTargetPosition()
		end

		function ModifierCheckBrokenGuid()
			return nUtil.SPID("ModifierCheckBroken")
		end

		function ModifierCheckHelperGuid()
			return nUtil.SPID("ModifierCheckHelper")
		end

		function ModifierCheckForgetHelper()
			nModifier.registered[nUtil.SPID("ModifierCheckHelper")] = nil
			nModifier.registered[nUtil.SPID("ModifierCheckWitness")] = nil
			nModifier.registered[nUtil.SPID("ModifierCheckProperty")] = nil
			nModifier.registered[nUtil.SPID("ModifierCheckBroken")] = nil
			nModifier.registered[nUtil.SPID("ModifierCheckParent")] = nil
			nModifier.registered[nUtil.SPID("ModifierCheckListener")] = nil
			nModifier.registered[nUtil.SPID("ModifierCheckListensModifier")] = nil
			nModifier.registered[nUtil.SPID("ModifierCheckBreaksOnTeleport")] = nil
			nAbility.scripts.ModifierCheckListensCast = nil
			nAbility.scripts.ModifierCheckSendsToItself = nil
			nAbility.scripts.ModifierCheckLetsGo = nil
			nAbility.scripts.ModifierCheckReadsTargetLater = nil
			nAbility.scripts.ModifierCheckChannel = nil
			nAbility.scripts.ModifierCheckWatcher = nil
			nAbility.scripts.ModifierCheckWaits = nil
			nAbility.scripts.ModifierCheckFails = nil
			nAbility.scripts.ModifierCheckCancelled = nil
			nAbility.scripts.ModifierCheckDeactivateFails = nil
			nAbility.scripts.ModifierCheckStealthCast = nil
			nAbility.scripts.ModifierCheckCancelledWithChild = nil
			nAbility.scripts.ModifierCheckFinishes = nil
			nAbility.scripts.ModifierCheckDrains = nil
			ModifierCheckSnapshots = nil
			-- RegisterAbility also lists an ability as a modifier (one registry, as in the client)
			for _, name in ipairs({ "ModifierCheckWaits", "ModifierCheckFails", "ModifierCheckCancelled", "ModifierCheckDeactivateFails",
				"ModifierCheckStealthCast", "ModifierCheckCancelledWithChild", "ModifierCheckFinishes",
				"ModifierCheckListensCast", "ModifierCheckSendsToItself", "ModifierCheckLetsGo", "ModifierCheckChannel", "ModifierCheckWatcher",
				"ModifierCheckReadsTargetLater", "ModifierCheckDrains" }) do
				nModifier.registered[nUtil.SPID(name)] = nil
			end
		end

		-- An ability has an instance number of its own, which can equal a modifier's id.
		function ModifierCheckAbilityChange(agent, abilityInstance)
			nThread.Create(agent, function()
				CastContext.Set({ instanceId = abilityInstance })
				nAttribute.AddAttributeModifier(agent, nAttributeType.Strength, 5)
			end)
		end

		function ModifierCheckMarkNothing(agent, running)
			nThread.Create(agent, function()
				CastContext.Set(ModifierEngine.GetContext(running))
				nModifier.MarkForDelete(agent, nModifier.GetFirstModifierByGUID(agent, 1))
			end)
		end

		-- Only a running modifier's id runs the function, inside that modifier.
		function ModifierCheckCallInContext(agent, running, ended, result)
			nThread.Create(agent, function()
				local calls = 0
				local function count()
					calls = calls + 1
				end
				local before = CastContext.Get()
				nModifier.CallFunctionInContext(kObjIDNone, count)
				nModifier.CallFunctionInContext(nil, count)
				nModifier.CallFunctionInContext(ended, count)
				result.skipped = calls == 0
				result.agent = nModifier.CallFunctionInContext(running, nModifier.GetMyAgentID)
				result.restored = CastContext.Get() == before
			end)
		end

		function ModifierCheckChangeInside(running, object)
			nThread.Create(object, function()
				CastContext.Set(ModifierEngine.GetContext(running))
				nAttribute.AddAttributeModifier(object, nAttributeType.Strength, 5)
			end)
		end

		function ModifierCheckImmunityDetails(agent, guid)
			local modifier = nModifier.registered[guid]
			return "number=" .. tostring(nAttributeType.ImmuneToSlow)
				.. " seen=" .. tostring(nAttribute.GetAttributeValue(agent, nAttributeType.ImmuneToSlow))
				.. " canUse=" .. tostring(modifier.CanUseModifier and modifier.CanUseModifier(agent, agent, 1))
				.. " descriptors=" .. tostring(modifier.descriptors)
		end

		function ModifierCheckFindStacking()
			for guid, modifier in pairs(nModifier.registered) do
				if modifier.activationType == nActivationType.Stacks and modifier[nAbilityFns.HandleEvent] then
					return guid
				end
			end
		end

		function ModifierCheckAll()
			local guids = {}
			for guid in pairs(nModifier.registered) do
				guids[#guids + 1] = guid
			end
			table.sort(guids)
			return guids
		end
	)lua";

	constexpr const char* mobNounName = "ZelemBasicHybrid.Noun";
	// Its AI definition names ZelemBasicMeleePassive, which needs no function the server lacks.
	constexpr const char* passiveNounName = "ZelemBasicMelee.Noun";
	constexpr int longestSlowMs = 15000;
	constexpr float mobHealth = 100000;

	class Checker {
		public:
			Checker(Game::Instance& game, Game::Lua& lua, std::ostream& report) :
				mGame(game), mLua(lua), mReport(report), mState(lua.GetState()), mPackets(std::make_shared<std::vector<std::string>>()) {
				const auto packets = mPackets;
				mGame.StartOffline(std::make_shared<SporeNet::User>("modifier-check"), [packets](std::string_view packet) {
					packets->emplace_back(packet);
				});
			}

			void RunAll() {
				const auto slow = utils::hash_id("QuantumSlowModifier");
				CheckSlowAppliesAndExpires(slow);
				CheckImmunityRefuses(slow);
				CheckStacking();
				CheckDeathEndsIt(slow);
				CheckScriptCanEndIt(slow);
				CheckDestroyedAgentLeavesNothing(slow);
				CheckAbilityChangeOutlivesModifier(slow);
				CheckMissingIdMarksNothing(slow);
				CheckCallInContextNeedsARunningModifier(slow);
				CheckFullyResistedIsRefused(slow);
				CheckReusedIdKeepsItsChanges(slow);
				CheckResetAnimationReachesTheClient();
				CheckPrimaryAttributeCanBeRead();
				CheckHashedModulesLoad();
				CheckSecondCastRuns();
				CheckDistanceCanBeRead();
				CheckMeleeArcFindsTargets();
				CheckFailedCastRunsDeactivate();
				CheckFailedDeactivateUndoesItsChanges();
				CheckDeactivateCanDeleteObjects(slow);
				CheckDeactivateCanRequestItself();
				CheckMarkedObjectsOutlastDeactivate();
				CheckCanUseReadsItsOwnContext();
				CheckFailedStartEndsIt();
				CheckReusedThreadForgetsItsCast();
				CheckBehaviorStepsShareTheirData();
				CheckEndlessScriptIsEnded();
				CheckRankWithoutCast();
				CheckMoveToTheDeadWaits();
				CheckHealingIsScaled();
				CheckReusedThreadHasPlainGlobals();
				CheckChildThreadEndsWithIt();
				CheckDamageReachesHandlers();
				CheckShields();
				CheckBlockingModifiers();
				CheckProtectionsEnd();
				CheckWeaknesses();
				CheckOwnTypeHitsHarder();
				CheckThornsIgnoreTheLevel();
				CheckFirstHordes();
				CheckScriptCorrections();
				CheckDamageSource();
				CheckRejectedModifiers();
				CheckStrafeMoves();
				CheckDistanceToLine();
				CheckAllyDeathIsKnown();
				CheckPrivateTableStartsMissing();
				CheckEventAnswersEndOrKeep();
				CheckCastEndedFromItselfEndsAtItsWait();
				CheckReleasedAgentLeavesItRunning();
				CheckLettingGoEndsOnlyAChannel();
				CheckCastKeepsItsTargetPoint();
				CheckTeleportBreaksRoot();
				CheckChannelEndsOnNewAction();
				CheckLostModifierEndsWatcher(slow);
				CheckTurtleOpensAgain();
				CheckCopyMakesNoCopies();
				CheckEndsWithItsTick();
				CheckSwapEndsFieldMedicBuff();
				CheckThornsHitsMeleeAttackerBack();
				CheckMobPassiveStartsOnce();
				CheckKillObjectEndsPassive();
				CheckDronePassiveSpawnsDrone();
				CheckAuraSlowsEnemyInside();
				CheckHealersProtectEachOtherOnce();
				CheckWreathOrbsStrikeAndEnd();
				CheckStealthEndsOnUsedAbility();
				CheckCastKeepsItsSnapshot();
				CheckStealthCastKeepsItsStealth();
				CheckTimeBubbleEnds();
				CheckElectronSphereFlies();
				CheckCancelledCastUndoesItsChanges("ModifierCheckCancelled", "cancelled-cast-undoes-its-changes");
				CheckCancelledCastUndoesItsChanges("ModifierCheckCancelledWithChild", "cancelled-cast-with-child-undoes-its-changes");
				CheckJumpLandsWhereItAimed();
				CheckLineFindsMobOnIt();
				CheckRequestTakesTheAskersRank();
				CheckHeroInReserveIsOutOfReach();

				sol::protected_function forget = mState["ModifierCheckForgetHelper"];
				forget();
				RunEveryScript();
			}

		private:
			Game::ObjectPtr Spawn() {
				auto object = mGame.GetObjectManager().Create(utils::hash_id(mobNounName));
				if (object) {
					object->SetAttributeValue(Game::AttributeType::MaxHealth, mobHealth);
					object->SetHealth(mobHealth);
				}
				return object;
			}

			uint32_t Request(const Game::ObjectPtr& agent, const Game::ObjectPtr& initiator, uint32_t guid, int rank = 1) {
				sol::table result = mState.create_table();
				sol::protected_function request = mState["ModifierCheckRequest"];
				sol::protected_function_result called = request(agent->GetId(), initiator->GetId(), guid, rank, result);
				if (!called.valid()) {
					sol::error error = called;
					std::cout << "Modifier request failed: " << error.what() << std::endl;
					return 0;
				}
				return result.get_or("id", 0u);
			}

			void Wait(int milliseconds) {
				for (int waited = 0; waited < milliseconds; waited += 20) {
					std::this_thread::sleep_for(std::chrono::milliseconds(20));
					mGame.Update();
				}
			}

			bool Saw(std::string_view packet) const {
				return std::find(mPackets->begin(), mPackets->end(), packet) != mPackets->end();
			}

			void Report(const char* name, bool good, const std::string& details) {
				mReport << "MODIFIER " << name << (good ? " good " : " wrong ") << details << "\n";
			}

			const Game::ModifierManager& Manager() {
				return mGame.GetModifiers().GetManager();
			}

			void CheckSlowAppliesAndExpires(uint32_t slow) {
				using Game::AttributeType;

				auto agent = Spawn();
				auto caster = Spawn();
				const float before = agent->GetAttributeValue(AttributeType::MovementSpeedBuff);

				mPackets->clear();
				const auto id = Request(agent, caster, slow);
				// The slow changes speed in its Tick, which starts on the next update (as in the client).
				mGame.GetLua().Update();
				const float during = agent->GetAttributeValue(AttributeType::MovementSpeedBuff);
				const auto remaining = Manager().GetRemainingMs(id, mGame.GetTime());
				Report("slow-lowers-speed", id != 0 && during < before && Saw("ModifierCreated"),
					"before=" + std::to_string(before) + " during=" + std::to_string(during) + " remainingMs=" + std::to_string(remaining));

				int waited = 0;
				for (; waited < longestSlowMs && Manager().Get(id); waited += 100) {
					Wait(100);
				}

				const float after = agent->GetAttributeValue(AttributeType::MovementSpeedBuff);
				Report("slow-expires-and-restores", !Manager().Get(id) && after == before && Saw("ModifierDeleted"),
					"after=" + std::to_string(after) + " waitedMs=" + std::to_string(waited));
			}

			void CheckImmunityRefuses(uint32_t slow) {
				auto agent = Spawn();
				auto caster = Spawn();
				agent->SetAttributeValue(Game::AttributeType::ImmuneToSlow, 1);

				const float before = agent->GetAttributeValue(Game::AttributeType::MovementSpeedBuff);

				sol::protected_function describe = mState["ModifierCheckImmunityDetails"];
				const std::string details = describe(agent->GetId(), slow).get<std::string>();

				Request(agent, caster, slow);

				const auto running = Manager().GetAll(agent->GetId()).size();
				const float after = agent->GetAttributeValue(Game::AttributeType::MovementSpeedBuff);
				Report("immunity-refuses-slow", running == 0 && after == before,
					"running=" + std::to_string(running) + " after=" + std::to_string(after) + " " + details);
			}

			void CheckStacking() {
				sol::protected_function find = mState["ModifierCheckFindStacking"];
				sol::optional<uint32_t> guid = find();
				if (!guid) {
					Report("stacks-through-script", false, "no stacking modifier found");
					return;
				}

				auto agent = Spawn();
				auto caster = Spawn();

				mPackets->clear();
				const auto first = Request(agent, caster, *guid);
				const auto second = Request(agent, caster, *guid);

				const auto instance = Manager().Get(first);
				const auto stacks = instance ? instance->stackCount : 0;
				Report("stacks-through-script", first != 0 && first == second && stacks == 2 && Saw("ModifierUpdated"),
					"guid=" + std::to_string(*guid) + " stacks=" + std::to_string(stacks));
			}

			void CheckDeathEndsIt(uint32_t slow) {
				auto agent = Spawn();
				auto caster = Spawn();
				const float before = agent->GetAttributeValue(Game::AttributeType::MovementSpeedBuff);

				const auto id = Request(agent, caster, slow);
				mGame.GetModifiers().OnAgentDeath(agent->GetId());
				mGame.GetModifiers().Update();

				Report("death-ends-modifier", id != 0 && !Manager().Get(id) &&
					agent->GetAttributeValue(Game::AttributeType::MovementSpeedBuff) == before, "");
			}

			void CheckScriptCanEndIt(uint32_t slow) {
				auto agent = Spawn();
				auto caster = Spawn();

				const auto id = Request(agent, caster, slow);
				sol::protected_function mark = mState["nModifier"]["MarkForDelete"];
				mark(agent->GetId(), id);
				Report("mark-for-delete-ends-at-once", id != 0 && !Manager().Get(id), "");
			}

			void CheckDestroyedAgentLeavesNothing(uint32_t slow) {
				auto agent = Spawn();
				auto caster = Spawn();

				const auto agentId = agent->GetId();
				const auto id = Request(agent, caster, slow);

				agent->MarkForDeletion();
				agent.reset();
				Wait(120);

				Report("destroyed-agent-leaves-nothing", id != 0 && !Manager().Get(id) && Manager().GetAll(agentId).empty(), "");
			}

			void CheckDeactivateCanDeleteObjects(uint32_t slow) {
				auto agent = Spawn();
				auto caster = Spawn();

				sol::protected_function helperGuid = mState["ModifierCheckHelperGuid"];
				const uint32_t guid = helperGuid();

				// Enough that adding them moves the list being walked to a new block of memory.
				std::vector<uint32_t> ids;
				sol::table objects = mState["ModifierCheckHelper"]["objects"];
				for (int index = 1; index <= 64; ++index) {
					const auto object = Spawn();
					objects[index] = object->GetId();
					ids.push_back(object->GetId());
				}

				// An object deleted during cleanup needs cleaning up too.
				const auto carrierId = ids.front();
				Request(mGame.GetObjectManager().Get(carrierId), caster, slow);

				const auto agentId = agent->GetId();
				const auto id = Request(agent, caster, guid);
				agent->MarkForDeletion();
				agent.reset();
				mGame.GetObjectManager().Update(0.05f);

				const auto left = std::count_if(ids.begin(), ids.end(), [this](uint32_t object) {
					return mGame.GetObjectManager().Get(object) != nullptr;
				});
				const auto leaked = Manager().GetAll(carrierId).size();
				Report("deactivate-can-delete-objects", id != 0 && left == 0 && leaked == 0 && Manager().GetAll(agentId).empty(),
					"left=" + std::to_string(left) + " leaked=" + std::to_string(leaked));
			}

			void EndNow(uint32_t id) {
				mGame.GetModifiers().MarkForDelete(id);
				mGame.GetModifiers().Update();
			}

			float Strength(const Game::ObjectPtr& object) {
				return object->GetAttributeValue(Game::AttributeType::Strength);
			}

			void CheckAbilityChangeOutlivesModifier(uint32_t slow) {
				auto agent = Spawn();
				auto caster = Spawn();
				const float before = Strength(agent);

				const auto id = Request(agent, caster, slow);
				sol::protected_function change = mState["ModifierCheckAbilityChange"];
				change(agent->GetId(), id);
				EndNow(id);

				Report("ability-change-outlives-modifier", id != 0 && Strength(agent) == before + 5,
					"before=" + std::to_string(before) + " after=" + std::to_string(Strength(agent)));
			}

			void CheckMissingIdMarksNothing(uint32_t slow) {
				auto agent = Spawn();
				auto caster = Spawn();

				const auto id = Request(agent, caster, slow);
				sol::protected_function mark = mState["ModifierCheckMarkNothing"];
				mark(agent->GetId(), id);
				mGame.GetModifiers().Update();

				Report("missing-id-marks-nothing", id != 0 && Manager().Get(id), "");
				EndNow(id);
			}

			void CheckCallInContextNeedsARunningModifier(uint32_t slow) {
				auto agent = Spawn();
				auto other = Spawn();
				auto caster = Spawn();

				const auto running = Request(agent, caster, slow);
				const auto ended = Request(other, caster, slow);
				EndNow(ended);

				sol::table result = mState.create_table();
				sol::protected_function call = mState["ModifierCheckCallInContext"];
				call(agent->GetId(), running, ended, result);

				const bool skipped = result.get_or("skipped", false);
				const bool restored = result.get_or("restored", false);
				const double seen = result.get_or("agent", 0.0);
				Report("call-in-context-needs-a-running-modifier",
					running != 0 && ended != 0 && skipped && restored && seen == agent->GetId(),
					"skipped=" + std::to_string(skipped) + " restored=" + std::to_string(restored) + " agent=" + std::to_string(seen));
				EndNow(running);
			}

			void CheckFullyResistedIsRefused(uint32_t slow) {
				auto agent = Spawn();
				auto caster = Spawn();
				agent->SetAttributeValue(Game::AttributeType::DebuffDuration, 1);
				agent->SetAttributeValue(Game::AttributeType::CrowdControlDurationDecrease, 1);

				const auto id = Request(agent, caster, slow);
				const auto running = Manager().GetAll(agent->GetId()).size();

				Report("fully-resisted-is-refused", id == 0 && running == 0, "running=" + std::to_string(running));
				for (uint32_t left : Manager().GetAll(agent->GetId())) {
					EndNow(left);
				}
			}

			void CheckReusedThreadForgetsItsCast() {
				auto object = Spawn();
				sol::table result = mState.create_table();
				sol::protected_function check = mState["ModifierCheckStaleCast"];
				check(object->GetId(), result);

				const bool reused = result.get_or("reused", false);
				const bool stale = result.get_or("stale", true);
				Report("reused-thread-forgets-its-cast", reused && !stale,
					"reused=" + std::to_string(reused) + " stale=" + std::to_string(stale));
			}

			void CheckBehaviorStepsShareTheirData() {
				auto object = Spawn();
				sol::table behavior = mState["ModifierCheckBehavior"];

				Game::BehaviorRunner runner(*object);
				runner.Run("ModifierCheckBehavior");
				runner.Exit();
				const int ticked = behavior.get_or("ticked", 0);
				const int left = behavior.get_or("left", 0);

				Report("behavior-steps-share-their-data", ticked == 42 && left == 42,
					"ticked=" + std::to_string(ticked) + " left=" + std::to_string(left));
			}

			// One script that never waits must not hold up the server, neither at its start nor after a wait.
			void CheckEndlessScriptIsEnded() {
				auto& lua = mGame.GetLua();
				const auto run = [&](const char* code) {
					const sol::function script = sol::state_view(mState).load(code).get<sol::function>();
					auto* thread = lua.SpawnThread();
					const auto ticket = lua.TrackThread(thread);
					const bool ran = thread->call<void>(script);
					return std::pair(ran, ticket);
				};
				std::ostringstream output;
				auto* console = std::cout.rdbuf(output.rdbuf());
				const bool atItsStart = run("while true do end").first;
				const auto [waited, ticket] = run("nThread.WaitForXSeconds(0.01) while true do end");
				Wait(100);
				const bool isRunning = lua.IsThreadRunning(ticket);
				const bool othersRun = run("return 1").first;
				std::cout.rdbuf(console);
				Report("endless-script-is-ended", !atItsStart && waited && !isRunning && othersRun,
					"at_start=" + std::to_string(atItsStart) + " waited=" + std::to_string(waited) + " running=" + std::to_string(isRunning) + " others_run=" + std::to_string(othersRun));
			}

			// A behavior asks for its rank although it is no cast.
			void CheckRankWithoutCast() {
				auto& lua = mGame.GetLua();
				const sol::function script = sol::state_view(mState).load("ModifierCheckRank = { nAbility.GetRank(), nAbility.GetRankedValue({ 7, 8 }) }").get<sol::function>();
				const bool ran = lua.SpawnThread()->call<void>(script);
				const sol::optional<sol::table> answer = mState["ModifierCheckRank"];
				const int rank = answer ? answer->get_or(1, -1) : -1;
				Report("rank-without-a-cast", ran && rank == 0, "ran=" + std::to_string(ran) + " rank=" + std::to_string(rank));
			}

			// An enemy that circles its target asks to move there again and again. When the target was just killed, that
			// never waited, and held up the server.
			void CheckMoveToTheDeadWaits() {
				const auto agent = Spawn();
				const auto target = Spawn();
				target->SetHealth(0);
				auto& lua = mGame.GetLua();
				mState["ModifierCheckMoves"] = 0;
				auto* thread = lua.SpawnThread();
				const auto ticket = lua.TrackThread(thread);
				const sol::function script = sol::state_view(mState).load(std::format(
					"for i = 1, 3 do nThread.MoveTowardObject({}, {}, 2, true, false, 0.2) ModifierCheckMoves = i end", agent->GetId(), target->GetId())).get<sol::function>();
				const bool ran = thread->call<void>(script);
				const bool waits = lua.IsThreadRunning(ticket) && mState["ModifierCheckMoves"] == 0;
				Wait(400);
				const bool ends = !lua.IsThreadRunning(ticket) && mState["ModifierCheckMoves"] == 3;
				Report("move-to-the-dead-waits", ran && waits && ends, "waits=" + std::to_string(waits) + " ends=" + std::to_string(ends));
			}

			// Most of the game's scripts leave the scaling out and mean it. A missing snapshot ended the script, and
			// anything brought back the dead.
			void CheckHealingIsScaled() {
				const auto healer = Spawn();
				healer->SetAttributeValue(Game::AttributeType::HealIncrease, 1.f);
				const auto target = Spawn();
				const auto heal = [&](float health, const char* snapshot, const char* rest) {
					target->SetHealth(health);
					const sol::protected_function script = sol::state_view(mState).load(std::format(
						"return (nGameObject.HealDamage({}, {}, 2, 0{}))", snapshot, target->GetId(), rest)).get<sol::protected_function>();
					const sol::protected_function_result healed = script();
					return healed.valid() ? healed.get<float>() : -1.f;
				};
				const auto own = std::format("nGameObject.GetAttributeSnapshot({})", healer->GetId());
				const float unscaled = heal(5, own.c_str(), ", 0, false");
				const float scaled = heal(5, own.c_str(), "");
				const float byNobody = heal(5, "nil", "");
				const float dead = heal(0, own.c_str(), "");
				const float revived = heal(0, own.c_str(), ", 0, false, true");
				Report("healing-is-scaled", unscaled == 2 && scaled > 3.9f && std::abs(scaled - byNobody * 2) < 0.1f && dead == 0 && revived == 2,
					std::format("unscaled={} scaled={} nobody={} dead={} revived={}", unscaled, scaled, byNobody, dead, revived));
			}

			// A cast gives its thread the ability's environment. The thread is renewed when it is
			// freed, so "reused" is expected to be false: the point is that the globals are plain.
			void CheckReusedThreadHasPlainGlobals() {
				auto agent = Spawn();
				const auto ability = mLua.GetAbility(utils::hash_id("ModifierCheckFinishes"));
				ability->FindNumberedTick();
				ability->Tick(agent, nullptr, glm::vec3(0.f), 1);

				sol::table result = mState.create_table();
				sol::protected_function check = mState["ModifierCheckThreadGlobals"];
				check(agent->GetId(), result);

				const bool reused = result.get_or("reused", false);
				const bool plain = result.get_or("plain", false);
				Report("reused-thread-has-plain-globals", plain, "reused=" + std::to_string(reused) + " plain=" + std::to_string(plain));
			}

			void CheckChildThreadEndsWithIt() {
				auto agent = Spawn();
				auto caster = Spawn();

				sol::protected_function parentGuid = mState["ModifierCheckParentGuid"];
				const uint32_t guid = parentGuid();
				const auto id = Request(agent, caster, guid);
				Wait(100);

				const int whileRunning = mState["ModifierCheckParent"]["ticks"];
				EndNow(id);
				const int atEnd = mState["ModifierCheckParent"]["ticks"];
				Wait(100);
				const int later = mState["ModifierCheckParent"]["ticks"];

				Report("child-thread-ends-with-it", id != 0 && whileRunning > 1 && later == atEnd,
					"whileRunning=" + std::to_string(whileRunning) + " atEnd=" + std::to_string(atEnd) + " later=" + std::to_string(later));
			}

			void CheckDamageReachesHandlers() {
				auto victim = Spawn();
				auto attacker = Spawn();

				sol::protected_function listenerGuid = mState["ModifierCheckListenerGuid"];
				const uint32_t guid = listenerGuid();
				Request(victim, victim, guid);
				Request(attacker, attacker, guid);

				Game::DamageReport hit;
				hit.victim = victim->GetId();
				hit.attacker = attacker->GetId();
				hit.amount = 25.f;
				mGame.ReportDamage(hit);

				sol::protected_function heard = mState["ModifierCheckHeard"];
				const uint32_t firstType = heard(1, "type");
				const uint32_t firstOther = heard(1, "other");
				const float firstAmount = heard(1, "amount");
				const uint32_t secondType = heard(2, "type");
				const uint32_t secondOther = heard(2, "other");

				const bool good = firstType == 1 && firstOther == attacker->GetId() && firstAmount == 25.f &&
					secondType == 8192 && secondOther == victim->GetId();
				Report("damage-reaches-handlers", good,
					"took=" + std::to_string(firstType) + "/" + std::to_string(firstOther) + "/" + std::to_string(firstAmount) +
					" dealt=" + std::to_string(secondType) + "/" + std::to_string(secondOther));
			}

			// The game's own shields: a trait that caps each hit, one that soaks up a few points, one that lets nothing
			// through, and one that only covers the front.
			void CheckShields() {
				const auto hit = [this](const char* shield, const glm::vec3& direction) {
					auto agent = Spawn();
					Request(agent, agent, utils::hash_id(shield));
					Wait(100);
					// Damage over time cannot be dodged.
					return agent->TakeDamage(
						nullptr, { 100.f, 100.f }, Game::DamageType::Life, Game::DamageSource::Physical, 0.f, Game::Descriptors::IsDoT, 1.f, direction
					);
				};
				const glm::vec3 facing(0.f, 1.f, 0.f); // As they spawn

				const auto capped = hit("Carapace_NPCAffixModifier", {});
				const auto soaked = hit("Shielded_NPCAffixModifier", {});
				const auto covered = hit("OmniShieldModifier", {});
				const auto front = hit("NomadShielderShield", -facing);
				const auto back = hit("NomadShielderShield", facing);

				const bool isAbsorbed = capped.damage >= 6.f && capped.damage < 20.f && soaked.absorbed >= 10.f && soaked.damage > 0.f &&
					std::abs(soaked.damage + soaked.absorbed - 100.f) < 0.01f;
				const bool isBlocked = covered.outcome == Game::HitOutcome::Immune && covered.damage == 0.f &&
					front.outcome == Game::HitOutcome::Immune && back.damage == 100.f;
				Report("shields-take-damage", isAbsorbed && isBlocked, std::format(
					"capped={:.1f} soaked={:.1f}+{:.1f} covered={:.1f} front={:.1f} back={:.1f}",
					capped.damage, soaked.damage, soaked.absorbed, covered.damage, front.damage, back.damage
				));
			}

			// A shock blocks its agent; the item that shocks attackers calls itself one too, but does not.
			void CheckBlockingModifiers() {
				const auto isBound = [&](const char* name) {
					const auto agent = Spawn();
					const auto* modifier = Manager().Get(Request(agent, agent, utils::hash_id(name)));
					return modifier && modifier->spec.bound;
				};
				const bool shock = isBound("ShockModifier");
				const bool stun = isBound("StunModifier");
				const bool field = isBound("Loot_ShockField");
				Report("blocking-modifiers", shock && stun && !field, std::format("shock={} stun={} shockfield={}", shock, stun, field));
			}

			// What ends the game's own protections: the Citadel shielder's shield goes when it is stunned, and a hidden
			// trapper shows itself with its first hit.
			void CheckProtectionsEnd() {
				const auto shield = utils::hash_id("NomadShielderShield");
				auto shielder = Spawn();
				Request(shielder, shielder, shield);
				Wait(100);
				const bool isUp = mGame.GetModifiers().GetManager().HasAny(shielder->GetId(), shield);
				Request(shielder, shielder, utils::hash_id("StunModifier"));
				Wait(100);
				const bool isDown = !mGame.GetModifiers().GetManager().HasAny(shielder->GetId(), shield);

				// Two hide, and one of them hits something. At rank 3 they hide after three seconds, for three seconds.
				constexpr int trapperRank = 3;
				const auto stealth = utils::hash_id("TrapperStealthModifier");
				const auto isHidden = [](const Game::ObjectPtr& trapper) { return trapper->GetStealthType() != Game::StealthType::None; };
				auto fighter = Spawn();
				auto idler = Spawn();
				Request(fighter, fighter, stealth, trapperRank);
				Request(idler, idler, stealth, trapperRank);
				for (int waited = 0; waited < 5000 && !(isHidden(fighter) && isHidden(idler)); waited += 100) {
					Wait(100);
				}
				const bool areHidden = isHidden(fighter) && isHidden(idler);

				Game::DamageReport hit;
				hit.victim = shielder->GetId();
				hit.attacker = fighter->GetId();
				hit.amount = 25.f;
				mGame.ReportDamage(hit);
				Wait(200);
				const bool isShown = !isHidden(fighter) && isHidden(idler);

				Report("protections-end", isUp && isDown && areHidden && isShown, std::format(
					"shieldUp={} shieldDown={} hidden={} attackerShown={}", isUp, isDown, areHidden, isShown));
			}

			// The game's own weaknesses: a debuff that makes hits hurt more, Skar's passive, which does so from behind,
			// and a shield that keeps debuffs off.
			void CheckWeaknesses() {
				const glm::vec3 facing(0.f, 1.f, 0.f); // As they spawn
				const auto damageTo = [&](const Game::ObjectPtr& victim, const Game::ObjectPtr& attacker, const glm::vec3& direction) {
					const auto attributes = std::make_shared<Game::Attributes>(*attacker->GetAttributeData());
					attributes->SetValue(Game::AttributeType::CriticalRating, 0.f);
					// Physical defense could dodge it.
					victim->SetAttributeValue(Game::AttributeType::PhysicalDefense, 0.f);
					return victim->TakeDamage(
						attributes, { 100.f, 100.f }, Game::DamageType::Life, Game::DamageSource::Physical, 0.f, Game::Descriptors::IsMelee, 1.f, direction
					).damage;
				};

				auto attacker = Spawn();
				auto weakened = Spawn();
				Request(weakened, attacker, utils::hash_id("PhysicalVulnerabilityModifier"));
				Wait(100);
				const float moreDamage = damageTo(weakened, attacker, -facing);

				auto skar = Spawn();
				Request(skar, skar, utils::hash_id("ShadowRavagerPassive"));
				Wait(100);
				const float front = damageTo(Spawn(), skar, -facing);
				const float back = damageTo(Spawn(), skar, facing);

				auto shielded = Spawn();
				Request(shielded, shielded, utils::hash_id("OmniShieldModifier"));
				const auto debuff = Request(shielded, attacker, utils::hash_id("PhysicalVulnerabilityModifier"));

				Report("weaknesses-raise-damage", moreDamage > 101.f && front == 100.f && std::abs(back - 125.f) < 0.1f && debuff == 0, std::format(
					"weakened={:.1f} front={:.1f} back={:.1f} debuff={}", moreDamage, front, back, debuff
				));
			}

			// An enemy of the hero's own genesis type hits it twice as hard, but not one of the hero's side or another enemy.
			void CheckOwnTypeHitsHarder() {
				const auto damageTo = [&](const Game::ObjectPtr& victim, const Game::ObjectPtr& attacker) {
					const auto attributes = std::make_shared<Game::Attributes>(*attacker->GetAttributeData());
					attributes->SetValue(Game::AttributeType::CriticalRating, 0.f);
					victim->SetAttributeValue(Game::AttributeType::PhysicalDefense, 0.f);
					return victim->TakeDamage(
						attributes, { 100.f, 100.f }, Game::DamageType::Life, Game::DamageSource::Physical, 0.f, Game::Descriptors::IsMelee, 1.f, glm::vec3(0.f, 1.f, 0.f)
					).damage;
				};
				const auto hero = Spawn(); // The same creature as the enemy, so of its type
				hero->SetTeam(1);
				hero->SetPlayerIndex(0);
				const auto ally = Spawn();
				ally->SetTeam(1);
				const auto enemy = Spawn();
				enemy->SetTeam(2);

				const float toHero = damageTo(hero, enemy), fromAlly = damageTo(hero, ally), toAlly = damageTo(ally, enemy);
				hero->SetPlayerIndex(0xFF);
				for (const auto& object : { hero, ally, enemy }) { // Later checks have bosses looking for enemies
					object->MarkForDeletion();
				}
				Report("own-type-hits-harder", toHero == 200.f && fromAlly == 100.f && toAlly == 100.f,
					std::format("hero={:.1f} from-ally={:.1f} ally={:.1f}", toHero, fromAlly, toAlly));
			}

			// The heroes' new items (docs/variants.md), with the script's own functions and a world that only notes what happens.
			void CheckVariants(const auto& check) {
				for (const auto& [name, script] : Game::VariantChecks()) {
					check(name, script);
				}
				check("probability-assault-throws-enemies-around", R"lua(
					local assault = nModifier.registered[nUtil.SPID("QuantumStateModifier")]
					local kept, moved, rank = {}, {}, 1
					local function stand(place, name, with) table.insert(kept, { place, name, place[name] }); place[name] = with end
					stand(nAbility, "GetRank", function() return rank end)
					stand(nAbility, "GetAgentID", function() return 1 end)
					stand(nGameObject, "GetTeam", function() return 1 end)
					stand(nGameObject, "GetPosition", function() return 0, 0, 0 end)
					stand(nGameObject, "RemoveEffect", function() end)
					stand(nGameObject, "IsAlive", function(id) return id ~= 4 end)
					stand(nGameObject, "ValidateHostileTarget", function(_, id) return id ~= 1 end)
					stand(nObjectManager, "GetObjectsInRadius", function(_, _, _, radius) return radius == 5 and { 1, 2, 3, 4 } or {} end)
					stand(nLocomotion, "TeleportObject", function(id, x) moved[#moved + 1] = id .. "@" .. x end)
					stand(nEvent, "Notify", function() end)
					stand(_G, "GetRandomJumpPositionInRange", function(_, near, far) return true, near + far, 0, 0 end)
					local said = {}
					local works, why = pcall(function()
						for _, at in ipairs({ 1, 2, 5, 6, 7, 8 }) do
							rank, moved = at, {}
							assault[nAbilityFns.Deactivate]()
							said[#said + 1] = at .. ":" .. table.concat(moved, "+")
						end
					end)
					for _, was in ipairs(kept) do was[1][was[2]] = was[3] end
					local all = table.concat(said, " ")
					return works and all == "1: 2: 5:2@20+3@20 6:2@20+3@20 7: 8:" and "good" or tostring(why) .. " " .. all
				)lua");
				check("probability-assault-triples-criticals", R"lua(
					local assault = nModifier.registered[nUtil.SPID("QuantumStateModifier")]
					local kept, own, event, now, rank, struck = {}, {}, {}, 100, 1, {}
					local function stand(place, name, with) table.insert(kept, { place, name, place[name] }); place[name] = with end
					stand(nAbility, "GetRank", function() return rank end)
					stand(nAbility, "GetAgentID", function() return 1 end)
					stand(nModifier, "GetMyAgentID", function() return 1 end)
					stand(nModifier, "GetInitiatorAttributeSnapshot", function() return 0 end)
					stand(nGameObject, "GetTeam", function() return 1 end)
					stand(nGameObject, "ValidateHostileTarget", function() return true end)
					stand(nGameSimulator, "GetGameTime", function() return now end)
					stand(nThreadData, "GetPrivateTable", function() return own end)
					stand(nAbility, "GetAbilityEventType", function() return event.type end)
					stand(nAbility, "GetAbilityEventGUIDData", function(_, slot) return slot == 1 and 9 or slot == 8 and event.critical or 0 end)
					for _, name in ipairs({ "Slow", "Stun", "Knockback", "AOE", "Banish" }) do
						stand(_G, "Do" .. name .. "Effect", function(id) struck[name] = (struck[name] or 0) + 1; struck.all = (struck.all or 0) + 1; assert(id == 9) end)
					end
					local said = {}
					local works, why = pcall(function()
						for _, case in ipairs({ { 1, 1 }, { 5, 1 }, { 7, 0 }, { 7, 1 }, { 8, 1 }, { 7, 1, true } }) do
							rank, struck, own = case[1], {}, { attackTime = 0, applyingDebuff = false }
							now = now + 10
							event = { type = case[3] and nAbilityEventFlags.TookDamage or nAbilityEventFlags.DealtDamage, critical = case[2] }
							assert(assault[nAbilityFns.HandleEvent](event) == true)
							local run = coroutine.wrap(assault[nAbilityFns.Tick])
							run(); run()
							for name, times in pairs(struck) do assert(name == "all" or times == 1, "twice the same") end
							said[#said + 1] = struck.all or 0
						end
					end)
					for _, was in ipairs(kept) do was[1][was[2]] = was[3] end
					local all = table.concat(said, " ")
					return works and all == "1 1 1 3 3 1" and "good" or tostring(why) .. " " .. all
				)lua");
				check("jinx-items-split-the-curse", R"lua(
					local curse, said = nModifier.registered[nUtil.SPID("VoodooTempestWeaken")], {}
					for _, rank in ipairs({ 1, 5, 7 }) do
						local given = {}
						Pretend({ { nAbility, "GetRank", function() return rank end }, { nModifier, "GetMyAgentID", function() return 1 end }, { nThread, "WaitForever", function() end },
							{ nAttribute, "AddAttributeModifier", function(_, kind, value) given[kind] = value end } }, curse[nAbilityFns.Tick])
						said[#said + 1] = string.format("%d:%g/%g/%g", rank, given[nAttributeType.DamageBuff] or 9, given[nAttributeType.PhysicalDamageIncrease] or 9, given[nAttributeType.EnergyDamageIncrease] or 9)
					end
					local all = table.concat(said, " ")
					return all == "1:-0.33/0.25/0.25 5:0/0.5/0.5 7:-0.5/0/0" and nAbility.scripts.VoodooTempestSupport.cooldown[7] == 20 and "good" or all
				)lua");
				check("arborus-items-health-or-fewer-stacks", R"lua(
					local might, said = nModifier.registered[nUtil.SPID("ArborealMightModifier")], {}
					for _, rank in ipairs({ 1, 5, 7 }) do
						local own, stacks, mods, nextId = {}, 1, {}, 0
						local answer = Pretend({ { nAbility, "GetRank", function() return rank end }, { nAbility, "GetAgentID", function() return 1 end },
							{ nThreadData, "CreatePrivateTable", function() return own end }, { nThreadData, "GetPrivateTable", function() return own end },
							{ nGameObject, "AddEffect", function() end }, { nModifier, "IncrementStackCount", function() stacks = stacks + 1 return true end },
							{ nModifier, "GetMyStackCount", function() return stacks end }, { nModifier, "ResetDuration", function() end },
							{ nAbility, "GetAbilityEventType", function() return nAbilityEventFlags.StackModifier end },
							{ nAttribute, "RemoveAttributeModifier", function(_, id) mods[id] = nil end },
							{ nAttribute, "AddAttributeModifier", function(_, kind, value, op) nextId = nextId + 1 mods[nextId] = { kind, value, op } return nextId end } }, function()
								might[nAbilityFns.Activate]()
								might[nAbilityFns.HandleEvent]({})
								might[nAbilityFns.HandleEvent]({})
								return "ran"
							end)
						local sum = {}
						for _, mod in pairs(mods) do sum[mod[1]] = (sum[mod[1]] or 0) + mod[2] end
						said[#said + 1] = string.format("%d:%g/%g/%d%s", rank, sum[nAttributeType.DamageBuff] or 0, sum[nAttributeType.MaxHealth] or 0, might.maxStackCount[rank], answer == "ran" and "" or tostring(answer))
					end
					local all = table.concat(said, " ")
					return all == "1:0.3/0/5 5:0/0.15/5 7:0.45/0/3" and "good" or all
				)lua");
				check("orion-items-steal-or-hasten", R"lua(
					local flux, said = nAbility.scripts.LightspeedTempestSupport, {}
					local haste = nUtil.SPID("LightSpeedHaste")
					for _, rank in ipairs({ 1, 5, 7 }) do
						local shortened, given, ended, damage = 0, {}, 0, 0
						local answer = Pretend({ { nGameObject, "GetTeam", function() return 1 end }, { nGameObject, "GetAttributeSnapshot", function() return 0 end }, { nGameObject, "IsAlive", function() return true end },
							{ nGameObject, "GetType", function() return kType_Creature end }, { nGameObject, "GetPosition", function() return 0, 0, 0 end },
							{ nGameObject, "ValidateHostileTarget", function(_, id) return id == 9 end }, { nGameObject, "ValidateFriendlyTarget", function(_, id) return id < 9 end },
							{ nSporeLabs, "CanBeDamaged", function() return true end }, { nAttribute, "GetAttributeValue", function() return 0 end },
							{ nObjectManager, "GetObjectsInRadius", function(_, _, _, radius) return radius == 10 and { 1, 2, 9 } or {} end },
							{ nAbility, "ScaleCooldownTime", function() shortened = shortened + 1 end }, { nAbility_Projectile_Template, "StandardDamage", function() damage = damage + 1 end },
							{ nModifier, "GetModifiersMatchingDescriptor", function() return { 11, 12, 13 } end }, { nModifier, "GetModifierGUID", function(id) return id == 13 and 200 or 100 end },
							{ nModifier, "GetRank", function(id) return id - 10 end }, { nModifier, "GetInitiatorAttributeSnapshot", function() return 0 end },
							{ nModifier, "MarkForDelete", function(from) assert(from == 9) ended = ended + 1 end },
							{ nModifier, "RequestModifier", function(to, from, guid, _, at) assert(from == 1) given[#given + 1] = to .. "=" .. (guid == haste and "haste" or guid) .. "@" .. at end } }, function()
								return flux.hitTargetCallback(5, 1, 9, 0, 0, 0, 0, rank, 0, 0)
							end)
						said[#said + 1] = rank .. ":" .. damage .. "/" .. shortened .. "/" .. ended .. "/" .. table.concat(given, "+") .. (answer == true and "" or tostring(answer))
					end
					local all = table.concat(said, " ")
					return all == "1:1/2/0/ 5:1/0/3/1=100@1+1=100@2+1=200@3 7:1/0/0/1=haste@7+2=haste@7" and "good" or all
				)lua");
				check("probability-assault-has-eight-ranks", R"lua(
					local ability = nAbility.scripts.QuantumState
					local same = ability.cooldown[7] == 20 and ability.stunDuration[5] == 1 and ability.stunDuration[6] == 0.5 and ability.duration[8] == 8
					return same and nModifier.registered[nUtil.SPID("QuantumStunModifier")].duration[7] == 1 and "good" or "cooldown " .. tostring(ability.cooldown[7])
				)lua");
			}

			// Replaces functions of the game while something runs: Pretend({ { nAbility, "GetRank", with }, ... }, run).
			void LoadPretend() {
				mState.safe_script(R"lua(
					function Pretend(stubs, run)
						local kept = {}
						for i, stub in ipairs(stubs) do kept[i] = stub[1][stub[2]]; stub[1][stub[2]] = stub[3] end
						local works, said = pcall(run)
						for i, stub in ipairs(stubs) do stub[1][stub[2]] = kept[i] end
						return said
					end
				)lua");
			}

			void CheckMoreCorrections(const auto& check) {
				check("maldri-weak-blow-is-weak-throughout", R"lua(
					local strike, rolls = nAbility.scripts.QuantumStrike, 1
					local function blow(roll)
						return Pretend({ { nAbility, "GetAgentID", function() return 1 end }, { nGameObject, "GetWeaponDamage", function() return { 100, 200 } end },
							{ math, "random", function() return roll end } }, function()
								local damage = strike:GetDamage()
								return string.format("%.0f-%.0f", damage[1], damage[2])
							end)
					end
					local kept = strike.hitEffect
					local said = blow(1) .. " " .. blow(2) .. " " .. blow(3)
					strike.hitEffect = kept
					return said:match("^33%-66 ") and not said:match("^33%-66 33%-66") and "good" or said
				)lua");
				check("viper-item-waits-the-shorter-time", R"lua(
					local modifier, waited = nModifier.registered[nUtil.SPID("LFPoisonRavager_Support_CooldownUpgradeModifier")]
					local said = Pretend({ { nAbility, "GetAgentID", function() return 1 end }, { nAbility, "GetRankedValue", function() return 20 end },
						{ nAttribute, "GetAttributeValue", function() return 0.1 end }, { nThread, "WaitForXSeconds", function(time) waited = time end } }, modifier[nAbilityFns.Tick])
					return waited and math.abs(waited - 18) < 0.001 and "good" or tostring(waited) .. " " .. tostring(said)
				)lua");
				check("krel-counts-only-abilities", R"lua(
					local krel, counted = nModifier.registered[nUtil.SPID("FireRavagerPassive")]
					local function use(descriptors)
						counted = 0
						local own = { abilityCounter = 0, stunReady = false, stunAbilities = {} }
						local said = Pretend({ { nAbility, "GetAgentID", function() return 1 end }, { nAbility, "GetAbilityEventType", function() return nAbilityEventFlags.UsedAbility end },
							{ nAbility, "GetAbilityEventIntData", function() return descriptors end }, { nAbility, "GetRankedValue", function() return 3 end },
							{ nThreadData, "GetPrivateTable", function() return own end }, { nModifier, "RequestModifier", function() counted = counted + 1; return 5 end },
							{ nGameObject, "AddEffect", function() end } }, function() return krel[nAbilityFns.HandleEvent]({}) end)
						return own.abilityCounter .. ":" .. tostring(said)
					end
					local said = table.concat({ use(nDescriptors.IsEnergyDamage), use(nAbility.scripts.PickUpLoot.descriptors), use(nAbility.scripts.InteractWithObelisk.descriptors),
						use(nAbility.scripts.DanceEmote.descriptors) }, " ")
					return said == "1:true 0:true 0:true 0:true" and "good" or said
				)lua");
				check("wraith-light-stays-until-the-end", R"lua(
					local buff, done = nModifier.registered[nUtil.SPID("Ghostform_MoveBuff_Modifier")], {}
					local said = Pretend({ { nModifier, "GetMyAgentID", function() return 1 end }, { nThread, "WaitForever", function() done[#done + 1] = "waits" end },
						{ nGameObject, "RemoveEffect", function(_, effect) done[#done + 1] = effect == buff.modifierEffect and "off" or "other" end } }, function()
							buff[nAbilityFns.Tick]()
							buff[nAbilityFns.Deactivate]()
						end)
					local all = table.concat(done, " ")
					return all == "waits off" and "good" or all .. " " .. tostring(said)
				)lua");
				check("controls-say-what-they-are", R"lua(
					local wrong = {}
					for name, kind in pairs({ PlasmaSentinelShock = "IsShock", StalkerShock = "IsShock", PlasmaRandom_WebbedLightning_ShockModifier = "IsShock",
						PsistormDebuff = "IsSilence", RocketSlow = "IsSlow" }) do
						local script = nModifier.registered[nUtil.SPID(name)]
						if not script or script.debuffDescriptors ~= nDebuffDescriptors[kind] or nBit.And(script.descriptors or 0, nDescriptors.IsDebuff) == 0 then wrong[#wrong + 1] = name end
					end
					return #wrong == 0 and "good" or table.concat(wrong, " ")
				)lua");
				check("stealthy-enemies-start-hidden", R"lua(
					local passive, seen, stealth = nModifier.registered[nUtil.SPID("NocturnaBasicStealthPassive")]
					local said = Pretend({ { nModifier, "GetMyAgentID", function() return 1 end }, { nGameObject, "SetIsVisible", function(_, visible) seen = visible end },
						{ nGameObject, "SetStealthType", function(_, kind) stealth = kind end } }, function()
							passive[nAbilityFns.Activate]()
							local hidden = seen == false and stealth == nStealthTypes.Supernatural
							passive[nAbilityFns.Deactivate]()
							return hidden and seen == true and stealth == nStealthTypes.None and "good" or "seen " .. tostring(seen)
						end)
					return tostring(said)
				)lua");
			}

			// docs/balance.md
			void CheckBalance(const auto& check) {
				check("tork-heals-by-what-he-cleansed", R"lua(
					local spores, heal, said = nAbility.scripts.Sporogenesis, nModifier.registered[nUtil.SPID("SporogenesisHot")], {}
					for _, debuffs in ipairs({ 0, 1, 3, 6 }) do
						local own, asked, healed, ended = {}, 0, {}, 0
						local answer = Pretend({ { nAbility, "GetAgentID", function() return 1 end }, { nAbility, "GetAgentAttributeSnapshot", function() return 0 end },
							{ nAbility, "GetRank", function() return 1 end }, { nModifier, "GetInitiatorAttributeSnapshot", function() return 0 end },
							{ nGameObject, "SetAnimationState", function() end }, { nGameObject, "GetPosition", function() return 0, 0, 0 end }, { nGameObject, "GetTeam", function() return 1 end },
							{ nGameObject, "ValidateFriendlyTarget", function() return true end }, { nObjectManager, "GetObjectsInRadius", function(_, _, _, radius) return radius == 8 and { 7 } or {} end },
							{ nThread, "WaitUntilTime", function() end }, { nThread, "WaitForXSeconds", function() end }, { nEvent, "Notify", function() end },
							{ nModifier, "GetModifiersMatchingDescriptor", function() local list = {} for i = 1, debuffs do list[i] = i end return list end },
							{ nModifier, "MarkForDelete", function() ended = ended + 1 end },
							{ nModifier, "RequestModifier", function(friend) assert(friend == 7) asked = asked + 1 return 9 end },
							{ nModifier, "CallFunctionInContext", function(id, note) assert(id == 9) note() end },
							{ nThreadData, "CreatePrivateTable", function() own = {} return own end }, { nThreadData, "GetPrivateTable", function() return own end },
							{ nGameObject, "HealDamage", function(_, _, amount) healed[#healed + 1] = amount[1] end } }, function()
								spores[nAbilityFns.Tick]()
								if asked > 0 then heal[nAbilityFns.Tick]() end
								return "ran"
							end)
						said[#said + 1] = answer == "ran" and ended == debuffs and #healed .. "x" .. (healed[1] or 0) or tostring(answer)
					end
					local all = table.concat(said, " ")
					return all == "0x0 5x3 5x9 5x12" and "good" or all
				)lua");
				check("balance-values-are-in-place", R"lua(
					local function script(name) return nModifier.registered[nUtil.SPID(name)] end
					local wrong = {}
					local function want(name, value, is) if value ~= is then wrong[#wrong + 1] = name .. "=" .. tostring(value) end end
					want("jinx", script("VoodooTempestWeaken").physicalDamageIncrease[1], 0.25)
					for _, name in ipairs({ "ChargedFistTaunt", "Modifier_TCShieldedSentinelActive_Taunt", "TauntModifier", "CitadelSpecificTwo_TauntModifier", "RoarTaunt", "BeastPetRoarTaunt" }) do want(name, script(name).aggro, 10000000) end
					want("titan", script("TCShieldedSentinelPassive").shieldDefScale[3], 0.333)
					want("arborus", script("EntanglingRush").hitGap, 3)
					want("slam", script("VerdanthBoss_GroundSlam").cooldown[3], 20)
					want("orcus", script("VerdanthBossMelee").damage[3][2], 30)
					want("minion", script("VerdanthBossMinionMelee").damage[2][1], 4)
					want("citadel", script("CitadelBossPassive").spawnChancePerTick[3], 0.25)
					want("stun", script("CitadelSpecialTwo_StunModifier").duration[3], 2)
					want("scope", script("ScopeBurn").tickDamage[3][1], 7)
					want("cast", script("CastScopeBurn").cooldown[1], 8)
					want("firebomb", script("ScaldronBasicFirebomb_FirebombDot").maxStackCount[3], 3)
					want("firebomb-time", math.floor(script("ScaldronBasicFirebomb_FirebombDot").duration * 10 + 0.5), 81)
					want("thorns", script("Thorns_NPCAffixModifier").damageReflectionPercent[3], 40)
					want("thorns-mark", nBit.And(script("Thorns_NPCAffixModifier").descriptors, 2 ^ 19), 2 ^ 19)
					return #wrong == 0 and "good" or table.concat(wrong, " ")
				)lua");
			}

			// With the game's own scripts, as they are once everything is loaded (docs/corrections.md).
			void CheckScriptCorrections() {
				const auto check = [this](const char* name, const char* script) {
					const sol::protected_function_result result = mState.safe_script(script, sol::script_pass_on_error);
					std::string said;
					if (result.valid()) {
						said = result.get<std::string>();
					} else {
						const sol::error error = result;
						said = error.what();
					}
					Report(name, said == "good", said);
				};
				check("orcus-shield-lets-a-tenth-through", R"lua(
					local percent = nModifier.registered[nUtil.SPID("VerdanthBossDamageReductionModifier")].damageReductionPercent
					return percent[1] == 0.75 and percent[2] == 0.8 and percent[3] == 0.9 and "good" or tostring(percent[3])
				)lua");
				check("chrono-flux-takes-a-third-off", R"lua(
					local scale = nAbility.scripts.LightspeedTempestSupport.cooldownScale
					return math.abs(scale - 0.67) < 0.001 and "good" or tostring(scale)
				)lua");
				check("physical-and-area-marks", R"lua(
					local function has(name, flag) return nBit.And(nAbility.scripts[name].descriptors, nDescriptors[flag]) ~= 0 end
					local smash = has("BeastSmash", "IsPhysicalDamage") and not has("BeastSmash", "IsEnergyDamage") and has("BeastSmash", "IsBasic")
					local mine = has("ClaymoreTrapDetonate", "IsAoE") and has("ClaymoreTrapDetonate", "IsEnergyDamage")
					return smash and mine and "good" or "smash=" .. tostring(smash) .. " mine=" .. tostring(mine)
				)lua");
				check("soul-link-is-replaced", R"lua(
					return nModifier.registered[nUtil.SPID("SoulLink")].activationType == nActivationType.Unique and "good" or "refuses"
				)lua");
				check("fiery-eruption-hits-all-at-once", R"lua(
					local takeDamage, isHostile, gameTime = nGameObject.TakeDamage, nGameObject.ValidateHostileTarget, nGameSimulator.GetGameTime
					local hit, now = {}, 100
					nGameObject.TakeDamage = function(_, target) hit[target] = (hit[target] or 0) + 1 end
					nGameObject.ValidateHostileTarget = function() return false end
					nGameSimulator.GetGameTime = function() return now end
					local ability, cast = nAbility.scripts.FireTempestSupport, { firstTime = false }
					local works, why = pcall(function()
						for target = 1, 3 do ability.OnDamage(0, target, 0, 1, 1, cast) end
						now = 101
						for target = 1, 4 do ability.OnDamage(0, target, 0, 1, 1, cast) end
					end)
					nGameObject.TakeDamage, nGameObject.ValidateHostileTarget, nGameSimulator.GetGameTime = takeDamage, isHostile, gameTime
					local all = hit[1] == 1 and hit[2] == 1 and hit[3] == 1 and hit[4] == nil
					return works and all and "good" or tostring(why) .. " hits=" .. table.concat({ hit[1] or 0, hit[2] or 0, hit[3] or 0, hit[4] or 0 }, ",")
				)lua");
				check("a-mutated-enemy-gets-a-trait", R"lua(
					local modifier = nModifier.registered[nUtil.SPID("Elite_Transform_Modifier")]
					local give, agent, wait, request = nGameObject.GiveEliteTraits, nAbility.GetAgentID, nThread.WaitUntilTime, nModifier.RequestModifier
					local order = {}
					nGameObject.GiveEliteTraits = function(id) order[#order + 1] = "trait" .. id end
					nAbility.GetAgentID = function() return 0 end
					nThread.WaitUntilTime = function() end
					nModifier.RequestModifier = function() order[#order + 1] = "elite" end
					local works, why = pcall(modifier[nAbilityFns.Tick])
					nGameObject.GiveEliteTraits, nAbility.GetAgentID, nThread.WaitUntilTime, nModifier.RequestModifier = give, agent, wait, request
					local said = table.concat(order, " ")
					return works and said == "elite trait0" and "good" or said .. " " .. tostring(why)
				)lua");
				check("pick-ups-show-the-hero-reaching", R"lua(
					local animate, agent = nGameObject.SetAnimationState, nAbility.GetAgentID
					local wrong = {}
					for name, animation in pairs({ PickUpQuestCrystal = "pickup_quest_crystal", PickUpCrystal = "pickup_catalyst", PickUpResurrectOrb = "pickup" }) do
						local shown
						nGameObject.SetAnimationState = function(id, state) shown = id == 7 and state end
						nAbility.GetAgentID = function() return 7 end
						pcall(nAbility.scripts[name][2]) -- There is nothing to take
						if shown ~= nUtil.SPID(animation) then wrong[#wrong + 1] = name .. "=" .. tostring(shown) end
					end
					nGameObject.SetAnimationState, nAbility.GetAgentID = animate, agent
					return #wrong == 0 and "good" or table.concat(wrong, " ")
				)lua");

				LoadPretend();
				CheckVariants(check);
				CheckMoreCorrections(check);
				CheckBalance(check);

				const auto target = Spawn();
				const sol::protected_function canLift = mState["nModifier"]["registered"][utils::hash_id("GravityStormModifier")]["CanUseModifier"];
				const bool liftsCommon = canLift(target->GetId()).get<bool>();
				target->SetAttributeValue(Game::AttributeType::ImmuneToKnockback, 1);
				target->SetAttributeValue(Game::AttributeType::ImmuneToPull, 1);
				const bool liftsImmune = canLift(target->GetId()).get<bool>();
				target->MarkForDeletion();
				Report("gravity-storm-spares-the-immune", liftsCommon && !liftsImmune, std::format("common={} immune={}", liftsCommon, liftsImmune));

				const auto magnos = Spawn();
				const float perPercent = magnos->GetRatingPerPercent();
				magnos->SetAttributeValue(Game::AttributeType::PhysicalDefense, 20.f * perPercent);
				magnos->SetAttributeValue(Game::AttributeType::EnergyDefense, 15.f * perPercent);
				const auto strongest = [&](Game::Descriptors descriptors) {
					return std::get<1>(Game::ScaleForAttacker(
						magnos.get(), nullptr, { 100.f, 100.f }, Game::DamageType::Spacetime, Game::DamageSource::Physical, 0.f, descriptors
					));
				};
				const float physicalBefore = strongest(Game::Descriptors::IsPhysicalDamage), energyBefore = strongest(Game::Descriptors::IsEnergyDamage);
				Request(magnos, magnos, utils::hash_id("BinarySentinelPassive"));
				const float physical = strongest(Game::Descriptors::IsPhysicalDamage) / physicalBefore;
				const float energy = strongest(Game::Descriptors::IsEnergyDamage) / energyBefore;
				magnos->MarkForDeletion();
				Report("resonance-raises-physical-attacks", std::abs(physical - 1.35f) < 0.001f && energy == 1.f, std::format("physical={:.3f} energy={:.3f}", physical, energy));

				const auto savage = mGame.GetObjectManager().Create(utils::hash_id("PC_LF_Tank2.Noun"));
				const auto beast = mGame.GetObjectManager().Create(utils::hash_id("BeastSentinelPet.Noun"));
				savage->SetPlayerIndex(0);
				beast->SetOwnerObject(savage);
				const auto bite = [&](float strength) {
					beast->SetAttributeValue(Game::AttributeType::Strength, strength);
					return std::get<1>(Game::ScaleForAttacker(
						beast.get(), nullptr, { 100.f, 100.f }, Game::DamageType::Life, Game::DamageSource::Physical, 0.05f, Game::Descriptors::IsPhysicalDamage
					));
				};
				const float strong = bite(28), weaker = bite(18); // The first eight points do not count
				savage->MarkForDeletion();
				beast->MarkForDeletion();
				Report("a-summon-strikes-with-its-heros-main-stat", std::abs(strong - 200.f) < 0.01f && std::abs(weaker - 150.f) < 0.01f, std::format("28:{:.1f} 18:{:.1f}", strong, weaker));
			}

			// The hordes on the way come only once everybody has finished 1-2, on every map a level can have then.
			void CheckFirstHordes() {
				auto& chain = mGame.GetChainData();
				const auto level = chain.GetLevelIndex();
				const auto seed = chain.GetLayoutSeed();
				const auto countHordes = [&](uint32_t index, uint32_t finished, int rolls) {
					chain.SetLevelByIndex(index, std::string());
					int hordes = 0;
					for (int i = 0; i < rolls; ++i) {
						Game::Level map;
						hordes += map.Load(chain.GetDifficultyName(), chain.GetName(), mGame.RollLayout(finished)) && map.HasHordeOnTheWay();
					}
					return hordes;
				};
				int early = 0;
				for (uint32_t index = 1; index <= 2; ++index) {
					early += countHordes(index, index - 1, 16);
				}
				const int later = countHordes(3, 2, 30), again = countHordes(1, 24, 30);
				chain.SetLevelByIndex(level, std::string());
				chain.SetLayoutSeed(seed);
				Report("first-horde-on-the-way-in-1-3", early == 0 && later > 0 && later < 30 && again > 0, std::format("before={} in-1-3={} of 30, 1-1-again={} of 30", early, later, again));
			}

			// An enemy hits harder on a later level, but its thorns throw back a share of a hit, not more.
			void CheckThornsIgnoreTheLevel() {
				auto& chain = mGame.GetChainData();
				const auto level = chain.GetLevelIndex();
				chain.SetLevelInstance(29); // 8-1
				const auto enemy = Spawn();
				const auto strongest = [&](Game::Descriptors descriptors) {
					return std::get<1>(Game::ScaleForAttacker(
						enemy.get(), nullptr, { 1.f, 1.f }, Game::DamageType::Life, Game::DamageSource::Physical, 0.f, descriptors
					));
				};
				const float hit = strongest(Game::Descriptors::IsMelee), thorns = strongest(Game::Descriptors::IgnoreDifficulty);
				chain.SetLevelInstance(level);
				enemy->MarkForDeletion();
				Report("thorns-ignore-the-level", hit > 5.f && thorns == 1.f, std::format("hit={:.2f} thorns={:.2f}", hit, thorns));
			}

			// Someone who rejects modifiers, like a charging enemy, takes none.
			void CheckRejectedModifiers() {
				const auto caster = Spawn();
				const auto agent = Spawn();
				const auto guid = utils::hash_id("PhysicalVulnerabilityModifier");
				agent->SetAttributeValue(Game::AttributeType::RejectModifier, 1.f);
				const auto refused = Request(agent, caster, guid);
				agent->SetAttributeValue(Game::AttributeType::RejectModifier, 0.f);
				const auto taken = Request(agent, caster, guid);
				Report("rejects-modifiers", refused == 0 && taken != 0, std::format("while={} after={}", refused, taken));
			}

			// Scripts give the place as three numbers, and then whom to face.
			void CheckStrafeMoves() {
				const auto agent = Spawn();
				const auto target = Spawn();
				sol::protected_function strafe = mState["nLocomotion"]["MoveToPointWhileFacingTarget"];
				const sol::protected_function_result moved = strafe(agent->GetId(), 3.f, 4.f, 0.f, target->GetId());
				const auto goal = agent->GetLocomotionData()->GetGoalPosition();
				Report("strafe-moves", moved.valid() && goal.x == 3.f && goal.y == 4.f, std::format("goal={:.1f},{:.1f}", goal.x, goal.y));
			}

			// Beside the line, and past its end.
			void CheckDistanceToLine() {
				sol::protected_function distance = mState["nMathUtil"]["DistanceToLine"];
				const sol::optional<float> beside = distance(5.f, 2.f, 0.f, 0.f, 0.f, 0.f, 10.f, 0.f, 0.f);
				const sol::optional<float> past = distance(13.f, 4.f, 0.f, 0.f, 0.f, 0.f, 10.f, 0.f, 0.f);
				Report("distance-to-line", beside == 2.f && past == 5.f, std::format("beside={} past={}", beside.value_or(-1.f), past.value_or(-1.f)));
			}

			// Those near it know of a death, and those far away do not.
			// Scripts start their counters only when they have no table yet (Zrin's rocks did not count).
			void CheckPrivateTableStartsMissing() {
				const sol::protected_function_result result = mState.safe_script(R"lua(
					local states = {}
					coroutine.wrap(function()
						states.before = nThreadData.GetPrivateTable() == nil
						nThreadData.CreatePrivateTable().count = 2
						states.after = nThreadData.GetPrivateTable().count == 2
					end)()
					return states.before, states.after
				)lua", sol::script_pass_on_error);
				const bool before = result.valid() && result.get<bool>(0);
				const bool after = result.valid() && result.get<bool>(1);
				Report("private-table-starts-missing", before && after, std::format("before={} after={}", before, after));
			}

			void CheckAllyDeathIsKnown() {
				const auto dying = Spawn();
				const auto near = Spawn();
				const auto far = Spawn();
				near->SetPosition(glm::vec3(3.f, 0.f, 0.f));
				far->SetPosition(glm::vec3(300.f, 0.f, 0.f));
				dying->SetHealth(0.f);
				Wait(100);

				sol::protected_function isActive = mState["nGameObject"]["IsStimulusActive"];
				sol::table flags = mState["nStimulusFlags"];
				const auto knows = [&](const Game::ObjectPtr& ally, const char* flag) {
					const sol::optional<bool> answer = isActive(ally->GetId(), flags[flag]);
					return answer.value_or(false);
				};
				const bool isKnown = knows(near, "AllyDied") && knows(near, "AllyOfSameTypeDied");
				Report("ally-death-is-known", isKnown && !knows(far, "AllyDied"), std::format("near={}", isKnown));
			}

			// The client looks up the class of whoever hurts its hero, and crashes on something without one.
			void CheckDamageSource() {
				const auto enemy = Spawn();
				const auto root = mGame.GetObjectManager().Create(utils::hash_id("DEST_prefab_nocturna_root_b.Noun"));
				const auto fromEnemy = Game::CombatSourceFor(enemy.get());
				const auto fromRoot = root ? Game::CombatSourceFor(root.get()) : 1u;
				Report("damage-source-has-a-class", fromEnemy == enemy->GetId() && fromRoot == 0 && Game::CombatSourceFor(nullptr) == 0,
					std::format("enemy={} root={}", fromEnemy, fromRoot));
			}

			// An event reaches the agent's running cast first, then its modifiers (0x9deca0). A handler
			// that returns nothing keeps both running; an explicit false ends both.
			void CheckEventAnswersEndOrKeep() {
				auto agent = Spawn();
				const auto castId = utils::hash_id("ModifierCheckListensCast");
				mLua.GetAbility(castId)->FindNumberedTick();
				sol::protected_function modifierGuid = mState["ModifierCheckListensModifierGuid"];
				const auto modifierId = Request(agent, agent, modifierGuid());

				RakNet::CombatData cast {};
				cast.abilityId = castId;
				cast.abilityRank = 1;
				mGame.UseAbility(agent, cast);
				Wait(100);

				sol::table events = mState["ModifierCheckEvents"];
				const auto interrupt = Game::AbilityEvent(Game::AbilityEventType::InterruptModifier);
				const auto& modifiers = mGame.GetModifiers().GetManager();

				events["answer"] = sol::lua_nil;
				mGame.SendAbilityEvent(agent->GetId(), interrupt);
				Wait(100);
				const std::string keptOrder = events.get_or<std::string>("order", "");
				const bool castKept = agent->GetLuaThread() != nullptr && events.get_or("castEnded", 0) == 0;
				const bool modifierKept = modifiers.Get(modifierId) != nullptr && events.get_or("modifierEnded", 0) == 0;
				Report("event-nil-keeps-cast-and-modifier", modifierId != 0 && keptOrder == "cm" && castKept && modifierKept,
					"order=" + keptOrder + " cast=" + std::to_string(castKept) + " modifier=" + std::to_string(modifierKept));

				events["answer"] = false;
				mGame.SendAbilityEvent(agent->GetId(), interrupt);
				Wait(100);
				const std::string endedOrder = events.get_or<std::string>("order", "");
				const bool castEnded = agent->GetLuaThread() == nullptr && events.get_or("castEnded", 0) == 1;
				const bool modifierEnded = modifiers.Get(modifierId) == nullptr && events.get_or("modifierEnded", 0) == 1;
				Report("event-false-ends-cast-and-modifier", endedOrder == "cmcm" && castEnded && modifierEnded,
					"order=" + endedOrder + " cast=" + std::to_string(castEnded) + " modifier=" + std::to_string(modifierEnded));

				// Ended, so they hear no more.
				mGame.SendAbilityEvent(agent->GetId(), interrupt);
				const std::string afterOrder = events.get_or<std::string>("order", "");
				Report("ended-scripts-hear-no-more-events", afterOrder == "cmcm", "order=" + afterOrder);
			}

			// A cast that sends an event to its own agent and ends on it is running then, so it ends at
			// its next wait instead of going on (the client defers it, 0x9de9c0).
			void CheckCastEndedFromItselfEndsAtItsWait() {
				auto agent = Spawn();
				const auto castId = utils::hash_id("ModifierCheckSendsToItself");
				mLua.GetAbility(castId)->FindNumberedTick();

				RakNet::CombatData cast {};
				cast.abilityId = castId;
				cast.abilityRank = 1;
				mGame.UseAbility(agent, cast);
				Wait(200);

				sol::table events = mState["ModifierCheckEvents"];
				const bool sent = events.get_or("afterSend", false);
				const bool ended = events.get_or("selfEnded", false);
				const bool resumed = events.get_or("resumed", false);
				Report("cast-ended-from-itself-ends-at-its-wait", sent && ended && !resumed && agent->GetLuaThread() == nullptr,
					"sent=" + std::to_string(sent) + " ended=" + std::to_string(ended) + " resumed=" + std::to_string(resumed));
			}

			// A player's next order stops a script that still holds its hero, and leaves one that let go: an obelisk
			// gave nothing to a hero that walked on at once.
			void CheckReleasedAgentLeavesItRunning() {
				auto agent = Spawn();
				const auto player = mGame.GetPlayers().begin()->second;
				RakNet::CombatData cast {};
				cast.abilityId = utils::hash_id("ModifierCheckLetsGo");
				cast.abilityRank = 1;
				mLua.GetAbility(cast.abilityId)->FindNumberedTick();
				sol::table events = mState["ModifierCheckEvents"];

				mGame.UseAbility(agent, cast);
				mGame.CancelAction(player, agent);
				Wait(500);
				const auto stopped = events.get_or("wentOn", 0) == 0;

				mGame.UseAbility(agent, cast);
				Wait(200);
				mGame.CancelAction(player, agent);
				Wait(400);
				const auto wentOn = events.get_or("wentOn", 0) == 1;
				Report("released-agent-leaves-the-script-running", stopped && wentOn,
					"stopped=" + std::to_string(stopped) + " wentOn=" + std::to_string(wentOn));
			}

			// The client tells of the attack button let go, also in the middle of the next swing, which then has to land.
			// Only a channelled cast ends on it.
			void CheckLettingGoEndsOnlyAChannel() {
				const auto player = mGame.GetPlayers().begin()->second;
				const auto runsAfterLettingGo = [&](std::string_view name) {
					auto agent = Spawn();
					RakNet::CombatData cast {};
					cast.abilityId = utils::hash_id(name);
					cast.abilityRank = 1;
					mLua.GetAbility(cast.abilityId)->FindNumberedTick();
					mGame.UseAbility(agent, cast);
					mGame.LetGoOfAttack(player, agent);
					const bool runs = mLua.HasCastOf(agent->GetId(), cast.abilityId);
					mGame.CancelAction(player, agent);
					return runs;
				};
				const bool swingRuns = runsAfterLettingGo("ModifierCheckCancelled");
				const bool channelRuns = runsAfterLettingGo("ModifierCheckChannel");
				mState["ModifierCheckChannel"]["ended"] = 0; // Counted by CheckChannelEndsOnNewAction too
				Report("letting-go-ends-only-a-channel", swingRuns && !channelRuns,
					"swing=" + std::to_string(swingRuns) + " channel=" + std::to_string(channelRuns));
			}

			// A cast keeps the point it was cast at for its whole run, also after it first waits.
			void CheckCastKeepsItsTargetPoint() {
				auto agent = Spawn();
				const auto castId = utils::hash_id("ModifierCheckReadsTargetLater");
				mLua.GetAbility(castId)->FindNumberedTick();

				RakNet::CombatData cast {};
				cast.abilityId = castId;
				cast.abilityRank = 1;
				cast.cursorPosition = glm::vec3(12.5f, -7.25f, 3.f);
				mGame.UseAbility(agent, cast);
				Wait(200);

				sol::table events = mState["ModifierCheckEvents"];
				const float x = events.get_or("targetX", 0.f);
				const float y = events.get_or("targetY", 0.f);
				const float z = events.get_or("targetZ", 0.f);
				Report("cast-keeps-its-target-point", x == 12.5f && y == -7.25f && z == 3.f,
					std::format("read={},{},{}", x, y, z));
			}

			// A teleport raises BreakRoot before the object moves (0xa09b2c); TeleportAndFace raises
			// none. The game's EntangleModifier hears it but stays, as in the client: its numbered
			// HandleEvent drops the template's false.
			void CheckTeleportBreaksRoot() {
				auto agent = Spawn();
				sol::protected_function spid = mState["nUtil"]["SPID"];
				sol::protected_function breaksGuid = mState["ModifierCheckBreaksOnTeleportGuid"];
				const auto breaks = Request(agent, agent, breaksGuid());
				const auto entangle = Request(agent, agent, spid("EntangleModifier"));
				Wait(100);
				const auto& modifiers = mGame.GetModifiers().GetManager();
				const bool started = breaks != 0 && entangle != 0 && modifiers.Get(breaks) && modifiers.Get(entangle);

				const auto at = agent->GetPosition();
				sol::protected_function teleportAndFace = mState["nLocomotion"]["TeleportAndFace"];
				teleportAndFace(agent->GetId(), at.x + 1.f, at.y, at.z, 1.f, 0.f, 0.f);
				const bool keptByFace = modifiers.Get(breaks) != nullptr;

				sol::protected_function teleport = mState["nLocomotion"]["TeleportObject"];
				teleport(agent->GetId(), at.x + 2.f, at.y, at.z);
				const bool broken = modifiers.Get(breaks) == nullptr;
				const bool entangleStays = modifiers.Get(entangle) != nullptr;

				Report("teleport-breaks-root", started && keptByFace && broken && entangleStays,
					"started=" + std::to_string(started) + " keptByFace=" + std::to_string(keptByFace) +
					" broken=" + std::to_string(broken) + " entangleStays=" + std::to_string(entangleStays));
			}

			// A channel that ends on StartedNewAction, as Sleeping Cloud's does, survives its own start,
			// ends when its agent casts again (an ability that needs its agent) and when it is given
			// somewhere to go (MoveToObject, 0xa149c0).
			void CheckChannelEndsOnNewAction() {
				auto agent = Spawn();
				auto target = Spawn();
				const auto channelId = utils::hash_id("ModifierCheckChannel");
				mLua.GetAbility(channelId)->FindNumberedTick();
				sol::table channel = mState["ModifierCheckChannel"];

				RakNet::CombatData cast {};
				cast.abilityId = channelId;
				cast.abilityRank = 1;
				mGame.UseAbility(agent, cast);
				Wait(100);
				const bool survivesStart = channel.get_or("ended", 0) == 0 && agent->GetLuaThread() != nullptr;

				mGame.UseAbility(agent, cast);
				Wait(100);
				const bool endsOnCast = channel.get_or("ended", 0) == 1 && agent->GetLuaThread() != nullptr;

				sol::protected_function moveTo = mState["Locomotion"]["MoveToObject"];
				moveTo(agent->GetId(), target->GetId());
				Wait(100);
				const bool endsOnMove = channel.get_or("ended", 0) == 2 && agent->GetLuaThread() == nullptr;

				Report("channel-ends-on-new-action", survivesStart && endsOnCast && endsOnMove,
					"survivesStart=" + std::to_string(survivesStart) + " endsOnCast=" + std::to_string(endsOnCast) +
					" endsOnMove=" + std::to_string(endsOnMove) + " ended=" + std::to_string(channel.get_or("ended", 0)));
			}

			// When the agent's last modifier of a GUID ends, its casts and modifiers hear
			// LostModifierOfType with that GUID (0x9e1261). A watcher that answers false on its GUID ends.
			void CheckLostModifierEndsWatcher(uint32_t slow) {
				auto agent = Spawn();
				const auto watcherId = utils::hash_id("ModifierCheckWatcher");
				mLua.GetAbility(watcherId)->FindNumberedTick();
				sol::table watcher = mState["ModifierCheckWatcher"];
				watcher["watched"] = slow;

				const auto id = Request(agent, agent, slow);
				RakNet::CombatData cast {};
				cast.abilityId = watcherId;
				cast.abilityRank = 1;
				mGame.UseAbility(agent, cast);
				Wait(100);
				const bool running = id != 0 && agent->GetLuaThread() != nullptr && watcher.get_or("ended", 0) == 0;

				mGame.GetModifiers().MarkForDelete(id);
				Wait(100);
				const bool ended = agent->GetLuaThread() == nullptr && watcher.get_or("ended", 0) == 1;

				Report("lost-modifier-ends-watcher", running && ended && watcher.get_or("heard", 0) == 1,
					"id=" + std::to_string(id) + " running=" + std::to_string(running) + " ended=" + std::to_string(ended) +
					" heard=" + std::to_string(watcher.get_or("heard", 0)));
			}

			// Overdrive's modifier waits until the player's Overdrive is over, and the stealthy boss's sense until it
			// has an enemy. Both are bound to their agent's life, but done when their tick returns.
			void CheckEndsWithItsTick() {
				const auto hero = Spawn();
				const auto overdrive = Request(hero, hero, utils::hash_id("OverdriveModifier")); // Its player has none running
				const bool isOn = hero->GetAttributeValue(Game::AttributeType::ImmuneToSlow) > 0;
				const auto boss = Spawn();
				const auto sense = Request(boss, boss, utils::hash_id("BossStealthDetect"));
				Wait(200);
				const bool isOverdriveOver = Manager().Get(overdrive) == nullptr && hero->GetAttributeValue(Game::AttributeType::ImmuneToSlow) == 0;
				const bool stillSenses = Manager().Get(sense) != nullptr; // Nobody found yet
				Report("ends-with-its-tick", isOn && isOverdriveOver && stillSenses,
					std::format("on={} over={} senses={}", isOn, isOverdriveOver, stillSenses));
			}

			// Nashira's script marks her copy right after making it, and gives it the health she has left. Without the
			// mark the copies split as well, and the fight never ended.
			void CheckCopyMakesNoCopies() {
				const auto bossNoun = utils::hash_id("ShadowBoss.Noun");
				const auto boss = mGame.SpawnCreature(bossNoun, { 500.f, 500.f, 0.f }, glm::identity<glm::quat>());
				if (!boss) {
					Report("copy-makes-no-copies", false, "no boss");
					return;
				}
				Game::PassiveModifiers(mLua).Start(boss);
				const auto split = [this](const Game::ObjectPtr& object) {
					object->SetHealth(object->GetMaxHealth() * 0.5f);
					mGame.SendAbilityEvent(object->GetId(), Game::AbilityEvent(Game::AbilityEventType::TookDamage));
					Wait(100);
					RakNet::CombatData cast {};
					cast.abilityId = utils::hash_id("ShadowBossDuplicate");
					cast.abilityRank = 1;
					mGame.UseAbility(object, cast);
					Wait(2000);
				};
				const auto getCopies = [&] {
					std::vector<Game::ObjectPtr> copies;
					for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
						if (object != boss && object->GetNoun() && object->GetNoun()->GetId() == bossNoun) {
							copies.push_back(object);
						}
					}
					return copies;
				};

				Wait(100);
				split(boss);
				const auto copies = getCopies();
				const auto health = copies.empty() ? 0.f : copies.front()->GetHealth();
				if (!copies.empty()) {
					split(copies.front());
				}
				const auto later = getCopies().size();
				Report("copy-makes-no-copies", copies.size() == 1 && health == boss->GetHealth() && later == 1,
					std::format("copies={} health={} of={} later={}", copies.size(), health, boss->GetHealth(), later));
				for (const auto& copy : getCopies()) {
					copy->MarkForDeletion();
				}
				boss->MarkForDeletion();
			}

			// The Nomad turtle takes no debuff in its shell, and must again once the shell is gone (ModifierInstanceRemoved).
			void CheckTurtleOpensAgain() {
				auto turtle = Spawn();
				auto& modifiers = mGame.GetModifiers();
				Request(turtle, turtle, utils::hash_id("NomadSpecialThreePassiveModifier"));
				Wait(100);
				turtle->SetHealth(mobHealth * 0.4f);
				mGame.SendAbilityEvent(turtle->GetId(), Game::AbilityEvent(Game::AbilityEventType::TookDamage));
				Wait(100);
				const auto* shell = modifiers.GetManager().FindFirst(turtle->GetId(), utils::hash_id("NomadSpecialThreeTurtleModifier"));
				const bool isClosed = shell && turtle->GetAttributeValue(Game::AttributeType::ImmuneToDebuffs) > 0;
				if (shell) {
					modifiers.MarkForDelete(shell->id);
				}
				Wait(100);
				const bool isOpen = turtle->GetAttributeValue(Game::AttributeType::ImmuneToDebuffs) == 0;
				Report("turtle-opens-again", isClosed && isOpen, "closed=" + std::to_string(isClosed) + " open=" + std::to_string(isOpen));
			}

			// The game's FieldMedicHealthBuff ends when its hero leaves the field (PlayerSwap).
			void CheckSwapEndsFieldMedicBuff() {
				auto agent = Spawn();
				sol::protected_function spid = mState["nUtil"]["SPID"];
				const auto id = Request(agent, agent, spid("FieldMedicHealthBuff"));
				Wait(100);
				const auto& modifiers = mGame.GetModifiers().GetManager();
				const bool started = id != 0 && modifiers.Get(id) != nullptr;

				if (auto events = mGame.GetActionEvents()) {
					events->PlayerSwap(agent->GetId());
				}
				Wait(100);
				const bool ended = modifiers.Get(id) == nullptr;

				Report("swap-ends-field-medic-buff", started && ended,
					"id=" + std::to_string(id) + " started=" + std::to_string(started) + " ended=" + std::to_string(ended));
			}

			// ZelemBasicMelee's AI definition names its passive, which no script requests.
			void CheckMobPassiveStartsOnce() {
				auto mob = mGame.GetObjectManager().Create(utils::hash_id(passiveNounName));
				if (!mob || !mob->GetNoun()) {
					Report("mob-passive-starts-once", false, "no ZelemBasicMelee noun");
					return;
				}

				Game::PassiveModifiers passives(mLua);
				const uint32_t first = passives.Start(mob);
				const uint32_t second = passives.Start(mob);

				const auto running = Manager().GetAll(mob->GetId());
				const bool isPassive = running.size() == 1 &&
					Manager().Get(running.front())->spec.guid == utils::hash_id("ZelemBasicMeleePassive");
				Report("mob-passive-starts-once", isPassive && first != 0 && second == 0,
					"running=" + std::to_string(running.size()) + " second=" + std::to_string(second) +
					" named=" + std::to_string(Game::PassiveModifiers::NamedBy(*mob->GetNoun())) +
					" ai=" + std::to_string(mob->GetNoun()->GetAIDefinition() != nullptr));
			}

			// Beams (twin laser, plasma wall) ask for what lies along a line, with the game's own call.
			void CheckLineFindsMobOnIt() {
				auto mob = Spawn();
				if (!mob) {
					Report("line-finds-mob-on-it", false, "no mob");
					return;
				}
				const auto at = mob->GetPosition();
				sol::protected_function along = mState["nObjectManager"]["GetObjectsAlongLine"];
				// As TargetUtils calls it, with the type in the radius' place.
				const sol::object creature = mState["kType_Creature"];
				auto countOn = [&](float sideways) -> size_t {
					sol::protected_function_result result = along(at.x - 10, at.y + sideways, at.z + 0.5f, at.x + 10, at.y + sideways, at.z + 0.5f, creature);
					if (!result.valid() || result.get_type() != sol::type::table) {
						return SIZE_MAX;
					}
					size_t found = 0;
					for (const auto& entry : result.get<sol::table>()) {
						found += entry.second.as<uint32_t>() == mob->GetId();
					}
					return found;
				};

				// New objects reach the spatial index on a later update, which can take a few.
				size_t onLine = 0;
				for (int waited = 0; waited < 500 && onLine == 0; waited += 20) {
					Wait(20);
					onLine = countOn(0);
				}
				const size_t beside = countOn(20);
				Report("line-finds-mob-on-it", onLine == 1 && beside == 0,
					"on=" + std::to_string(onLine) + " beside=" + std::to_string(beside));
				mob->MarkForDeletion();
			}

			// Bosses and pets end through nGameObject.KillObject, which must die like a killing hit.
			void CheckKillObjectEndsPassive() {
				auto mob = mGame.GetObjectManager().Create(utils::hash_id(passiveNounName));
				if (!mob || !mob->GetNoun() || Game::PassiveModifiers(mLua).Start(mob) == 0) {
					Report("kill-object-ends-passive", false, "no passive to end");
					return;
				}

				sol::protected_function kill = mState["nGameObject"]["KillObject"];
				const bool called = kill(mob->GetId()).valid();
				mGame.GetModifiers().Update();

				const auto left = Manager().GetAll(mob->GetId()).size();
				Report("kill-object-ends-passive", called && mob->GetHealth() <= 0 && left == 0,
					"health=" + std::to_string(mob->GetHealth()) + " left=" + std::to_string(left));
			}

			// The nomad drone passive makes its drone with nObjectManager.CreateCreature and gives it an owner.
			void CheckDronePassiveSpawnsDrone() {
				auto agent = Spawn();
				sol::protected_function spid = mState["nUtil"]["SPID"];
				const auto id = Request(agent, agent, spid("NomadWithDronePassive"));
				Wait(100);

				const uint32_t droneNoun = utils::hash_id("NomadDrone.Noun");
				size_t drones = 0;
				size_t owned = 0;
				for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
					if (object->GetNoun() && object->GetNoun()->GetId() == droneNoun) {
						++drones;
						owned += object->GetOwnerObject() == agent;
					}
				}
				Report("drone-passive-spawns-drone", id != 0 && drones == 1 && owned == 1,
					"id=" + std::to_string(id) + " drones=" + std::to_string(drones) + " owned=" + std::to_string(owned));
			}

			bool HasModifier(const Game::ObjectPtr& object, uint32_t guid) {
				for (uint32_t id : Manager().GetAll(object->GetId())) {
					const auto instance = Manager().Get(id);
					if (instance && instance->spec.guid == guid && !instance->markedForDelete) {
						return true;
					}
				}
				return false;
			}

			// The game's Zelem slow aura puts its slow on an enemy inside its trigger volume and takes
			// it off when the enemy leaves. Its own agent is never slowed, and the volume goes with it.
			// modifier_stealth shows its agent again when the agent uses an ability.
			void CheckStealthEndsOnUsedAbility() {
				auto agent = Spawn();
				sol::protected_function spid = mState["nUtil"]["SPID"];
				const auto id = Request(agent, agent, spid("StealthModifier"));
				Wait(100);
				const auto hidden = agent->GetStealthType();

				mGame.ReportUsedAbility(agent->GetId(), 0);
				Wait(100);
				const auto after = agent->GetStealthType();

				Report("stealth-ends-on-used-ability", id != 0 && hidden != Game::StealthType::None && after == Game::StealthType::None,
					"id=" + std::to_string(id) + " hidden=" + std::to_string(static_cast<int>(hidden)) +
					" after=" + std::to_string(static_cast<int>(after)));
			}

			// Only the attack itself steals life: the cast's own snapshot has it, its agent does not.
			void CheckCastKeepsItsSnapshot() {
				RakNet::CombatData cast {};
				cast.abilityId = utils::hash_id("ModifierCheckDrains");
				cast.abilityRank = 1;
				mLua.GetAbility(cast.abilityId)->FindNumberedTick();
				mGame.UseAbility(Spawn(), cast);
				Wait(100);

				sol::table stolen = mState["ModifierCheckSnapshots"];
				const float begun = stolen["begun"].get_or(-1.f);
				const float retaken = stolen["retaken"].get_or(-1.f);
				const float agent = stolen["agent"].get_or(-1.f);
				Report("cast-keeps-its-snapshot", begun == 0.f && retaken == 1.f && agent == 0.f, std::format("begun={} retaken={} agent={}", begun, retaken, agent));
			}

			// A cast that stealths its caster must not be broken by its own UsedAbility event, but the
			// next ability the agent uses shows it again.
			void CheckStealthCastKeepsItsStealth() {
				auto agent = Spawn();
				const auto stealthId = utils::hash_id("ModifierCheckStealthCast");
				const auto waitsId = utils::hash_id("ModifierCheckWaits");
				mLua.GetAbility(stealthId)->FindNumberedTick();
				mLua.GetAbility(waitsId)->FindNumberedTick();

				RakNet::CombatData cast {};
				cast.abilityId = stealthId;
				cast.abilityRank = 1;
				mGame.UseAbility(agent, cast);
				Wait(100);
				const auto hidden = agent->GetStealthType();

				cast.abilityId = waitsId;
				mGame.UseAbility(agent, cast);
				Wait(100);
				const auto after = agent->GetStealthType();

				Report("stealth-cast-keeps-its-stealth", hidden != Game::StealthType::None && after == Game::StealthType::None,
					"hidden=" + std::to_string(static_cast<int>(hidden)) + " after=" + std::to_string(static_cast<int>(after)));
			}

			// Vex's time bubble (SpacetimeRandom2, ability_delaying_sphere) is an object that lasts 12
			// seconds and then deletes itself. Runs the real ability, so this check takes about 14 s.
			void CheckTimeBubbleEnds() {
				auto agent = Spawn();
				const auto ability = mLua.GetAbility(utils::hash_id("SpacetimeRandom2"));
				if (!agent || !ability) {
					Report("time-bubble-ends", false, "no agent or ability");
					return;
				}

				// Only what the cast adds: corpses of earlier checks go in the meantime.
				std::set<uint32_t> before;
				const auto added = [this, &agent, &before] {
					size_t count = 0;
					for (const auto& object : mGame.GetObjectManager().GetObjectsInRadius(Game::BoundingSphere(agent->GetPosition(), 30.f), {})) {
						count += object != agent && !object->IsMarkedForDeletion() && !before.contains(object->GetId());
					}
					return count;
				};

				for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
					before.insert(object->GetId());
				}
				RakNet::CombatData cast {};
				cast.abilityId = utils::hash_id("SpacetimeRandom2");
				cast.abilityRank = 1;
				cast.cursorPosition = agent->GetPosition();
				mGame.UseAbility(agent, cast);
				Wait(1500);
				const auto during = added();
				Wait(12500);
				const auto after = added();

				Report("time-bubble-ends", during > 0 && after == 0, "during=" + std::to_string(during) + " after=" + std::to_string(after));
			}

			// Blitz's Electron Sphere is a squad ability shot through the projectile template, which
			// reads the hero's shared ability offset as three numbers. The sphere is an object.
			void CheckElectronSphereFlies() {
				auto agent = Spawn();
				const auto count = [this, &agent] {
					size_t objects = 0;
					for (const auto& object : mGame.GetObjectManager().GetObjectsInRadius(Game::BoundingSphere(agent->GetPosition(), 60.f), {})) {
						objects += !object->IsMarkedForDeletion();
					}
					return objects;
				};

				const auto before = count();
				RakNet::CombatData cast {};
				cast.abilityId = utils::hash_id("PlasmaRandom_LightningBall");
				cast.abilityRank = 1;
				cast.cursorPosition = agent->GetPosition() + glm::vec3(10.f, 0.f, 0.f);
				mGame.UseAbility(agent, cast);
				Wait(1000);
				const auto during = count();
				Report("electron-sphere-flies", during > before, "before=" + std::to_string(before) + " during=" + std::to_string(during));
			}

			// Blitz's Plasma Wreath (bytecode of modifier_lightningrogue_support.lua): every checkInterval
			// (2 s) one orb strikes the first enemy within 5, and the wreath ends with its last orb.
			// Rank 2 has 4 orbs: strikes at about 2, 4, 6 and 8 s.
			void CheckWreathOrbsStrikeAndEnd() {
				const glm::vec3 spot(-500.f, 500.f, 0.f);
				auto agent = Spawn();
				auto enemy = Spawn();
				agent->SetTeam(1);
				enemy->SetTeam(2);
				agent->SetPosition(spot);
				enemy->SetPosition(spot + glm::vec3(2.f, 0.f, 0.f));
				const float before = enemy->GetHealth();

				sol::protected_function spid = mState["nUtil"]["SPID"];
				const auto id = Request(agent, agent, spid("LightningRogueSupportModifier"), 2);
				std::string timeline;
				for (int step = 0; step < 19; ++step) {
					Wait(500);
					timeline += " " + std::to_string(static_cast<int>(before - enemy->GetHealth()));
				}
				const bool runningAfterFirst = id != 0;
				const float afterFirst = enemy->GetHealth();
				const bool ended = id != 0 && !Manager().Get(id);
				Report("wreath-orbs-strike-and-end", runningAfterFirst && afterFirst < before && ended,
					"id=" + std::to_string(id) + " health=" + std::to_string(before) + "->" + std::to_string(afterFirst) +
					"->" + std::to_string(enemy->GetHealth()) + " ended=" + std::to_string(ended) + " lost every 0.5 s:" + timeline);
				agent->MarkForDeletion();
				enemy->MarkForDeletion();
			}

			void CheckAuraSlowsEnemyInside() {
				auto* volumes = mGame.GetTriggerVolumes();
				const size_t volumesBefore = volumes ? volumes->Count() : 0;

				// Away from the other checks' mobs, which sit at the origin.
				const glm::vec3 spot(500.f, 500.f, 0.f);
				auto agent = Spawn();
				auto enemy = Spawn();
				agent->SetTeam(1);
				enemy->SetTeam(2);
				agent->SetPosition(spot);
				enemy->SetPosition(spot + glm::vec3(5.f, 0.f, 0.f));

				sol::protected_function spid = mState["nUtil"]["SPID"];
				const uint32_t slow = spid("ZelemSlow");
				const auto id = Request(agent, agent, spid("ZelemSlowAura"));
				Wait(100);
				const bool inside = HasModifier(enemy, slow);
				const bool agentSlowed = HasModifier(agent, slow);

				enemy->SetPosition(spot + glm::vec3(60.f, 0.f, 0.f));
				Wait(100);
				const bool outside = HasModifier(enemy, slow);

				agent->MarkForDeletion();
				Wait(100);
				const size_t volumesAfter = volumes ? volumes->Count() : 0;

				Report("aura-slows-enemy-inside", id != 0 && inside && !agentSlowed && !outside && volumesAfter == volumesBefore,
					"id=" + std::to_string(id) + " inside=" + std::to_string(inside) + " agent=" + std::to_string(agentSlowed) +
					" outside=" + std::to_string(outside) + " volumes=" + std::to_string(volumesBefore) + "->" + std::to_string(volumesAfter));
			}

			// The Hypno Mantis protects its allies. One of its own kind it cannot raise, and that protection stays on, idle.
			void CheckHealersProtectEachOtherOnce() {
				const auto protection = utils::hash_id("ResurrectModifier");
				const glm::vec3 spot(500.f, 500.f, 0.f);
				auto healer = Spawn();
				auto other = Spawn();
				for (const auto& mob : { healer, other }) {
					mob->SetTeam(2);
					mob->SetPosition(spot);
				}
				Request(healer, healer, utils::hash_id("ResurrectAlliesAuraMod"));
				Wait(200);
				const auto idOf = [&](const Game::ObjectPtr& mob) {
					const auto instance = Manager().FindFirst(mob->GetId(), protection);
					return instance ? instance->id : 0;
				};
				const auto first = idOf(other);
				Wait(300);
				const auto later = idOf(other);
				Report("healers-protect-each-other-once", first != 0 && first == later, std::format("first={} later={}", first, later));
				healer->MarkForDeletion();
				other->MarkForDeletion();
			}

			// The exploding robot's stun: 0, 1 and 2 seconds for ranks 1 to 3, and only ranks 2 and 3 give it.
			// Taken as rank 1 it had no duration and held a hero until the player swapped.
			void CheckRequestTakesTheAskersRank() {
				const auto stun = utils::hash_id("CitadelMinionSuicideStun");
				auto agent = Spawn();
				sol::protected_function request = mState["ModifierCheckRequestFromRank"];
				request(agent->GetId(), stun, 2);
				Wait(200);
				const bool landed = Manager().HasAny(agent->GetId(), stun);
				Wait(1200);
				const bool ended = !Manager().HasAny(agent->GetId(), stun);
				Report("request-takes-the-askers-rank", landed && ended, std::format("landed={} ended={}", landed, ended));
				agent->MarkForDeletion();
			}

			// An enemy's attack that began before a swap hit, and poisoned, the hero that had left.
			void CheckHeroInReserveIsOutOfReach() {
				const auto stun = utils::hash_id("CitadelMinionSuicideStun");
				auto hero = Spawn();
				sol::protected_function request = mState["ModifierCheckRequestFromRank"];
				sol::protected_function hit = mState["ModifierCheckHit"];

				hero->SetAttributeValue(Game::AttributeType::PhysicalDefense, 0.f); // Could dodge it

				hero->SetInSquadReserve(true);
				const float before = hero->GetHealth();
				hit(hero->GetId());
				request(hero->GetId(), stun, 2);
				Wait(200);
				const bool isOutOfReach = hero->GetHealth() == before && !Manager().HasAny(hero->GetId(), stun);

				hero->SetInSquadReserve(false);
				hit(hero->GetId());
				request(hero->GetId(), stun, 2);
				Wait(200);
				const bool isBack = hero->GetHealth() < before && Manager().HasAny(hero->GetId(), stun);
				Report("hero-in-reserve-is-out-of-reach", isOutOfReach && isBack, std::format("outOfReach={} back={}", isOutOfReach, isBack));
				hero->MarkForDeletion();
			}

			// A script's jump, as charges and knockbacks make them: the object rises on the way and
			// lands its distance away, then stops jumping.
			void CheckJumpLandsWhereItAimed() {
				auto object = Spawn();
				const glm::vec3 start(-500.f, 500.f, 0.f);
				object->SetPosition(start);

				// 10 along +X at 20 a second, 1 to 3 high, the highest from 5 away.
				sol::protected_function jump = mState["nLocomotion"]["JumpInDirection"];
				sol::protected_function_result started = jump(object->GetId(), 1, 0, 0, 10, 20, 1, 0, 0, 1, 3, 5);
				const bool began = started.valid() && started.get_type() == sol::type::boolean && started.get<bool>();

				Wait(240);
				const auto& middle = object->GetPosition();
				const bool rose = middle.z > start.z + 1.f && middle.x > start.x + 2.f && middle.x < start.x + 9.f;
				Wait(500);
				const auto& end = object->GetPosition();
				const bool landed = std::abs(end.x - (start.x + 10.f)) < 0.01f && std::abs(end.z - start.z) < 0.01f;
				const bool jumping = object->GetLocomotionData() && object->GetLocomotionData()->IsJumping();

				Report("jump-lands-where-it-aimed", began && rose && landed && !jumping,
					"began=" + std::to_string(began) + " rose=" + std::to_string(rose) + " landed=" + std::to_string(landed) +
					" end=" + std::to_string(end.x - start.x) + "," + std::to_string(end.z - start.z));
				object->MarkForDeletion();
			}

			// The game's own thorns script, given a melee hit, hits the attacker back.
			void CheckThornsHitsMeleeAttackerBack() {
				auto victim = Spawn();
				auto attacker = Spawn();

				sol::protected_function spid = mState["nUtil"]["SPID"];
				const uint32_t guid = spid("ThornsModifier");
				const auto id = Request(victim, victim, guid);

				const float before = attacker->GetHealth();
				Game::DamageReport hit;
				hit.victim = victim->GetId();
				hit.attacker = attacker->GetId();
				hit.amount = 100.f;
				hit.descriptors = mState["nDescriptors"]["IsMelee"].get_or(0u);
				mGame.ReportDamage(hit);
				Wait(40);

				const float after = attacker->GetHealth();
				Report("thorns-hits-melee-attacker-back", id != 0 && after < before,
					"id=" + std::to_string(id) + " attacker=" + std::to_string(before) + "->" + std::to_string(after));
			}

			void CheckFailedStartEndsIt() {
				auto agent = Spawn();
				auto caster = Spawn();

				sol::protected_function brokenGuid = mState["ModifierCheckBrokenGuid"];
				const uint32_t guid = brokenGuid();

				const auto id = Request(agent, caster, guid);
				const bool startedRunning = id != 0 && static_cast<bool>(Manager().Get(id));
				Wait(100);

				const int stops = mState["ModifierCheckBroken"]["stops"];
				Report("failed-start-ends-it", startedRunning && !Manager().Get(id) && stops == 1,
					"id=" + std::to_string(id) + " left=" + std::to_string(static_cast<bool>(Manager().Get(id))) + " stops=" + std::to_string(stops));
			}

			void CheckDeactivateCanRequestItself() {
				auto agent = Spawn();
				auto caster = Spawn();

				sol::protected_function helperGuid = mState["ModifierCheckHelperGuid"];
				const uint32_t guid = helperGuid();

				sol::table helper = mState["ModifierCheckHelper"];
				helper["stops"] = 0;

				const auto agentId = agent->GetId();
				const auto id = Request(agent, caster, guid);
				helper["requestAgain"] = agentId;

				agent->MarkForDeletion();
				agent.reset();
				mGame.GetObjectManager().Update(0.05f);
				helper["requestAgain"] = sol::lua_nil;

				const int stops = helper["stops"];
				Report("deactivate-can-request-itself", id != 0 && stops == 1 && Manager().GetAll(agentId).empty(),
					"stops=" + std::to_string(stops) + " left=" + std::to_string(Manager().GetAll(agentId).size()));
			}

			void CheckReusedIdKeepsItsChanges(uint32_t slow) {
				auto agent = Spawn();
				auto caster = Spawn();
				auto other = Spawn();

				const auto otherId = other->GetId();
				const auto id = Request(agent, caster, slow);
				sol::protected_function change = mState["ModifierCheckChangeInside"];
				change(id, otherId);

				other->MarkForDeletion();
				other.reset();
				mGame.GetObjectManager().Update(0.05f);

				auto reused = Spawn();
				const float before = Strength(reused);
				reused->AddAttributeChange(static_cast<uint8_t>(Game::AttributeType::Strength), 5, Game::AttributeOp::Add);
				EndNow(id);

				// Ids are never reused now (a stale id cannot reach a new object), so this checks that a
				// modifier whose object went away takes nothing from the next object at its end.
				Report("removed-object-leaves-new-changes", reused->GetId() != otherId && Strength(reused) == before + 5,
					"newId=" + std::to_string(reused->GetId() != otherId) + " before=" + std::to_string(before) + " after=" + std::to_string(Strength(reused)));
			}

			void CheckMarkedObjectsOutlastDeactivate() {
				auto first = Spawn();
				auto second = Spawn();

				sol::protected_function helperGuid = mState["ModifierCheckHelperGuid"];
				sol::protected_function witnessGuid = mState["ModifierCheckWitnessGuid"];
				const uint32_t helperId = helperGuid();
				const uint32_t witnessId = witnessGuid();

				sol::table helper = mState["ModifierCheckHelper"];
				sol::table objects = helper["objects"];
				objects[1] = second->GetId();
				helper["first"] = first->GetId();
				helper["sawFirst"] = sol::lua_nil;

				Request(first, first, helperId);
				Request(second, second, witnessId);

				// Only the first object is marked here. Its deactivate marks the second.
				first->MarkForDeletion();
				first.reset();
				second.reset();
				mGame.GetObjectManager().Update(0.05f);

				const bool sawFirst = helper.get_or("sawFirst", false);
				Report("marked-objects-outlast-deactivate", sawFirst, "sawFirst=" + std::to_string(sawFirst));
			}

			void CheckCanUseReadsItsOwnContext() {
				auto agent = Spawn();

				sol::table helper = mState["ModifierCheckHelper"];
				sol::table result = mState.create_table();

				sol::protected_function request = mState["ModifierCheckPropertyRequest"];
				request(agent->GetId(), result);
				const double inThread = helper.get_or("sawProperty", 0.0);
				const bool restored = result.get_or("restored", false);

				sol::protected_function requestOnMain = mState["ModifierCheckPropertyRequestOnMain"];
				sol::protected_function_result onMain = requestOnMain(agent->GetId());
				const double mainValue = helper.get_or("sawProperty", 0.0);

				Report("can-use-reads-its-own-context", inThread == 7 && restored && onMain.valid() && mainValue == 8,
					"thread=" + std::to_string(inThread) + " restored=" + std::to_string(restored) + " main=" + std::to_string(mainValue));

				for (uint32_t running : Manager().GetAll(agent->GetId())) {
					EndNow(running);
				}
			}

			void CheckResetAnimationReachesTheClient() {
				auto agent = Spawn();

				mPackets->clear();
				sol::protected_function reset = mState["nGameObject"]["ResetAnimationState"];
				reset(agent->GetId());

				Report("reset-animation-reaches-the-client", Saw("SetAnimationState"), "");
			}

			void CheckPrimaryAttributeCanBeRead() {
				auto agent = Spawn();

				sol::protected_function primary = mState["nAttribute"]["GetPrimaryAttributeValue"];
				sol::protected_function_result result = primary(agent->GetId());

				Report("primary-attribute-can-be-read", result.valid(), "");
			}

			// This ability requires a module that only exists under the hash of its name.
			void CheckHashedModulesLoad() {
				sol::object ability = mState["nAbility"]["scripts"]["LightningRogueActive"];
				Report("hashed-modules-load", ability.is<sol::table>(), "");
			}

			void CheckSecondCastRuns() {
				auto agent = Spawn();
				const auto ability = mLua.GetAbility(utils::hash_id("ModifierCheckWaits"));
				ability->FindNumberedTick();

				ability->Tick(agent, nullptr, glm::vec3(0.f), 1);
				ability->Tick(agent, nullptr, glm::vec3(0.f), 1);
				Wait(120);

				sol::table cast = mState["ModifierCheckCast"];
				const int casts = cast["casts"];
				Report("second-cast-runs", casts == 2, "casts=" + std::to_string(casts));
			}

			// Scripts give a position with no height, then its radius. This facing is along X.
			void CheckMeleeArcFindsTargets() {
				sol::protected_function arc = mState["nMathUtil"]["CircleIntersectsArc"];
				constexpr float quarterTurn = 1.5707964f;

				sol::protected_function_result ahead = arc(1.f, 0.f, 0.5f, 0.f, 0.f, 1.f, 0.f, 2.f, quarterTurn);
				sol::protected_function_result behind = arc(-1.f, 0.f, 0.5f, 0.f, 0.f, 1.f, 0.f, 2.f, quarterTurn);

				const bool hitsAhead = ahead.valid() && ahead.get<bool>();
				const bool hitsBehind = !behind.valid() || behind.get<bool>();
				Report("melee-arc-finds-targets", hitsAhead && !hitsBehind,
					"ahead=" + std::to_string(hitsAhead) + " behind=" + std::to_string(hitsBehind));
			}

			void CheckDistanceCanBeRead() {
				auto first = Spawn();
				auto second = Spawn();
				first->SetPosition(glm::vec3(0.f));
				second->SetPosition(glm::vec3(3.f, 4.f, 0.f));

				sol::protected_function distance = mState["nGameObject"]["GetObjectDistance"];
				sol::protected_function_result result = distance(first->GetId(), second->GetId());
				sol::optional<float> value = result;
				const float expected = std::max(0.f, 5.f - first->GetFootprintRadius() - second->GetFootprintRadius());

				Report("distance-can-be-read", value && std::abs(*value - expected) < 0.001f,
					"distance=" + std::to_string(value.value_or(-1.f)) + " expected=" + std::to_string(expected));
			}

			// A cast the player cancels still runs its Deactivate step, so its stat change comes off.
			void CheckCancelledCastUndoesItsChanges(const char* abilityName, const char* checkName) {
				auto agent = Spawn();
				const auto ability = mLua.GetAbility(utils::hash_id(abilityName));
				ability->FindNumberedTick();

				const float before = agent->GetAttributeValue(Game::AttributeType::Strength);
				ability->Tick(agent, nullptr, glm::vec3(0.f), 1);
				const float during = agent->GetAttributeValue(Game::AttributeType::Strength);

				mLua.CancelThread(agent->GetLuaThread());
				const float after = agent->GetAttributeValue(Game::AttributeType::Strength);
				sol::table cancel = mState["ModifierCheckCancel"];
				const bool ended = cancel["ended"].get_or(false);
				cancel["ended"] = false;

				Report(checkName, during > before && after == before && ended && !agent->GetLuaThread(),
					"before=" + std::to_string(before) + " during=" + std::to_string(during) + " after=" + std::to_string(after) +
					" ended=" + std::to_string(ended));
			}

			// The client holds a cast's changes outside the script, so a Deactivate that dies cannot keep them.
			void CheckFailedDeactivateUndoesItsChanges() {
				auto agent = Spawn();
				const auto ability = mLua.GetAbility(utils::hash_id("ModifierCheckDeactivateFails"));
				ability->FindNumberedTick();

				const float before = agent->GetAttributeValue(Game::AttributeType::Strength);
				ability->Tick(agent, nullptr, glm::vec3(0.f), 1);
				const float during = agent->GetAttributeValue(Game::AttributeType::Strength);

				mLua.CancelThread(agent->GetLuaThread());
				const float after = agent->GetAttributeValue(Game::AttributeType::Strength);

				Report("failed-deactivate-undoes-its-changes", during > before && after == before,
					"before=" + std::to_string(before) + " during=" + std::to_string(during) + " after=" + std::to_string(after));
			}

			void CheckFailedCastRunsDeactivate() {
				auto agent = Spawn();
				const auto ability = mLua.GetAbility(utils::hash_id("ModifierCheckFails"));
				ability->FindNumberedTick();

				ability->Tick(agent, nullptr, glm::vec3(0.f), 1);

				sol::table cast = mState["ModifierCheckCast"];
				const uint32_t stopped = cast["stopped"];
				Report("failed-cast-runs-deactivate", stopped == agent->GetId(), "stopped=" + std::to_string(stopped));
			}

			// Not a pass or a fail: this finds which scripts need engine functions we do not have yet.
			void RunEveryScript() {
				sol::protected_function all = mState["ModifierCheckAll"];
				sol::table guids = all();

				size_t started = 0;
				std::vector<uint32_t> refused;
				std::vector<std::string> failures;

				for (const auto& [_, value] : guids) {
					const auto guid = value.as<uint32_t>();

					auto agent = Spawn();
					auto caster = Spawn();
					if (!agent || !caster) {
						continue;
					}

					// Errors from scripts go to the console.
					std::ostringstream output;
					auto* console = std::cout.rdbuf(output.rdbuf());

					const auto id = Request(agent, caster, guid);
					// A Tick starts on the update after Activate (as in the client); run it to its
					// first wait so its missing functions are reported too.
					mGame.GetLua().Update();
					for (uint32_t running : Manager().GetAll(agent->GetId())) {
						mGame.GetModifiers().MarkForDelete(running);
					}
					mGame.GetModifiers().Update();

					std::cout.rdbuf(console);

					const auto text = output.str();
					if (!text.empty()) {
						failures.push_back(std::to_string(guid) + " " + text.substr(0, text.find_first_of("\r\n", text.find('\n') + 1)));
					} else if (id != 0) {
						++started;
					} else {
						refused.push_back(guid);
					}

					auto& objects = mGame.GetObjectManager();
					agent->MarkForDeletion();
					caster->MarkForDeletion();
					objects.Update(0.05f);
				}

				mReport << "SCRIPTS started=" << started << " refused=" << refused.size() << " failed=" << failures.size() << "\n";
				for (uint32_t guid : refused) {
					mReport << "REFUSED " << guid << "\n";
				}
				for (const auto& failure : failures) {
					std::string line = failure;
					std::replace(line.begin(), line.end(), '\n', ' ');
					mReport << "FAILED " << line << "\n";
				}
			}

		private:
			Game::Instance& mGame;
			Game::Lua& mLua;
			std::ostream& mReport;
			sol::state_view mState;
			std::shared_ptr<std::vector<std::string>> mPackets;
	};
}

// Game
namespace Game {
	void ModifierCheck::Run(Instance& game, Lua& lua, const std::filesystem::path& reportPath) {
		std::ofstream report(reportPath);
		lua.LoadBuffer(helpers);

		Checker checker(game, lua, report);
		checker.RunAll();
	}
}
