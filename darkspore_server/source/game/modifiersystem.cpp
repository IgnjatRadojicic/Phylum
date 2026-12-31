
// Include
#include "modifiersystem.h"

#include "actionevents.h"
#include "combatevent.h"
#include "instance.h"
#include "lua.h"
#include "object.h"
#include "objectmanager.h"

#include "utils/functions.h"

#include <algorithm>
#include <array>

// Game
namespace Game {
	namespace {
		constexpr uint32_t kDeployBonus = utils::hash_id("Deploy_BonusModifier");
		constexpr uint32_t kResurrect = utils::hash_id("ResurrectModifier");

		// A tick that returns ends a modifier with no duration that is not bound to its agent's
		// life (scripts that stay on end their tick in WaitForever). The client never ends a modifier
		// on a returned tick (0x8f0fb0), so this is the server's.
		// Not a general rule: most heroes' passives also have no duration, are OnAgentDeath and
		// let their tick return, and must stay on. These are bound to their agent's life too, but are
		// done when their tick is:
		constexpr std::array kDoneWithTick {
			// Waits out the gear's invincibility time and returns; its Deactivate takes the Immune and
			// the shield off. Held on, every swapped-in hero stayed immune.
			kDeployBonus,
			// Acid Shell plays its opening and returns, and its passive waits for the end to take the
			// physical immunity off. Held on, it stayed shut and idle until it died.
			utils::hash_id("NomadSpecialThreeTurtleModifier"),
			// The poison of Tork's Sprout returns after six hits outside the cloud. The cloud gives no new
			// one to who still has it, so held on, a victim was poisoned once.
			utils::hash_id("SproutPoison"),
			// Returns once the player's Overdrive is over. Held on, the hero kept its immunities and half
			// damage, and the squad could not swap for the rest of the level.
			utils::hash_id("OverdriveModifier"),
			// A stealthy boss sees hidden heroes until it has found an enemy.
			utils::hash_id("BossStealthDetect"),
			// The Hypno Mantis' protection returns once its ally is more than 11 away, and the aura (8) gives a new
			// one only to who has none. Held on, an ally that strayed once stayed dead beside her.
			kResurrect,
		};

		// Blitz's Plasma Wreath returns once the last orb has struck, and its Deactivate takes the bubble
		// off. Only ranks 1-6, which have no duration.
		constexpr uint32_t kPlasmaWreath = utils::hash_id("LightningRogueSupportModifier");

		// Two Hypno Mantises cannot raise each other: the protection's tick returns at once for the giver's own kind, and it
		// stays on, idle. Ended, the aura gave it again on every tick.
		bool StaysWhenIdle(const ModifierSpec& spec) {
			return spec.guid == kResurrect;
		}

		bool EndsWithTick(const ModifierSpec& spec) {
			if (std::ranges::find(kDoneWithTick, spec.guid) != kDoneWithTick.end() || (spec.guid == kPlasmaWreath && spec.durationMs == 0)) {
				return true;
			}
			return spec.durationMs == 0 && spec.deactivation == DeactivationType::Default;
		}
	}

	ModifierSystem::ModifierSystem(Instance& game) : mGame(game) {}

	uint32_t ModifierSystem::Request(const ModifierSpec& spec, const ModifierDurationRules& rules, float seconds, uint32_t agent, uint32_t initiator, sol::table context) {
		using Action = ModifierDecision::Action;

		// A deactivate script can ask for a modifier on an agent that is on its way out, and a cast can
		// land on a hero that was swapped out meanwhile.
		const auto object = mGame.GetObjectManager().Get(agent);
		if (!object || object->IsMarkedForDeletion() || object->IsInSquadReserve()) {
			return 0;
		}

		// Put on and taken off within one frame, the client can miss the end and show the shield for good.
		if (spec.guid == kDeployBonus && object->GetAttributeValue(AttributeType::DeployBonusInvincibilityTime) <= 0) {
			return 0;
		}

		const auto source = mGame.GetObjectManager().Get(initiator);
		const bool wearsOff = spec.control && source && source->IsPlayerControlled();
		if (wearsOff && mControlFatigue.IsImmune(agent, *spec.control, mGame.GetTime())) {
			// One that stacks still lands on a target that has it (0x9e04e0).
			const bool isStack = spec.activation == ActivationType::Stacks && mManager.HasAny(agent, spec.guid);
			if (!isStack) {
				Trace("immune", spec.guid, 0, agent, initiator);
				mGame.SendCombatEvent(CombatEvent::Immune(agent));
				return 0;
			}
		}

		const auto duration = ResolveModifierDuration(seconds, rules);
		if (!duration) {
			Trace("resisted", spec.guid, 0, agent, initiator);
			return 0;
		}

		auto resolved = spec;
		resolved.durationMs = *duration;
		if (wearsOff) {
			resolved.durationMs = static_cast<uint32_t>(*duration * mControlFatigue.NextShare(agent, *spec.control, mGame.GetTime()));
		}

		if (mManager.IsOutranked(resolved, agent)) {
			Trace("outranked", spec.guid, 0, agent, initiator);
			return 0;
		}
		for (const auto id : mManager.GetInterrupted(resolved, agent)) {
			End(id);
		}

		const auto decision = mManager.Request(resolved, agent, initiator, mGame.GetTime());
		switch (decision.action) {
			case Action::Refused:
				Trace("refused", spec.guid, decision.id, agent, initiator);
				return 0;

			case Action::Refreshed:
				Trace("refreshed", spec.guid, decision.id, agent, initiator);
				SendUpdated(decision.id, true);
				return decision.id;

			case Action::Stacked:
				Trace("stacked", spec.guid, decision.id, agent, initiator);
				Stack(decision.id);
				return decision.id;

			case Action::Replaced:
				Finish(decision.replacedId);
				[[fallthrough]];

			case Action::Created:
				Trace("started", spec.guid, decision.id, agent, initiator);
				if (wearsOff) {
					mControlFatigue.Landed(agent, *spec.control, mGame.GetTime());
				}
				if (const auto ai = object->GetAI(); ai && spec.requiresAgent) {
					ai->LoseControl();
					// Nor does it walk on: Invincitron glided through his shield for seconds. A walk that a
					// stronger modifier leads, such as a fear's, goes on.
					if (GetManager().GetController(agent) == decision.id && object->HasLocomotionData()) {
						object->GetLocomotionData()->StopWalking();
					}
				}
				Start(decision.id, std::move(context));
				return decision.id;
		}
		return 0;
	}

	uint32_t ModifierSystem::RequestByGuid(uint32_t guid, uint32_t agent, const std::vector<float>& properties, int32_t rank) {
		auto& lua = mGame.GetLua();
		sol::state_view state(lua.GetState());
		const sol::protected_function request = state["nModifier"]["RequestModifier"];
		const sol::protected_function_result result = request(agent, agent, guid, sol::lua_nil, rank, sol::as_args(properties));
		if (!result.valid()) {
			const sol::error error = result;
			lua.Trace("ERROR modifier guid=" + std::to_string(guid) + " " + error.what());
			return 0;
		}
		return result.get<sol::optional<uint32_t>>().value_or(0);
	}

	void ModifierSystem::Update() {
		for (uint32_t id : mManager.GetFinished(mGame.GetTime())) {
			Finish(id);
		}
	}

	void ModifierSystem::OnAgentDeath(uint32_t agent) {
		for (uint32_t id : mManager.GetAll(agent)) {
			if (mManager.Get(id)->spec.deactivation == DeactivationType::OnAgentDeath) {
				mManager.MarkForDelete(id);
			}
		}
	}

	void ModifierSystem::OnAgentDestroyed(uint32_t agent) {
		mControlFatigue.Forget(agent);
		EndAll(agent);
	}

	void ModifierSystem::EndAll(uint32_t agent) {
		for (uint32_t id : mManager.GetAll(agent)) {
			Finish(id);
		}
	}

	void ModifierSystem::MarkForDelete(uint32_t id) {
		mManager.MarkForDelete(id);
	}

	bool ModifierSystem::IsRunning(uint32_t id) const {
		return mManager.Get(id) != nullptr;
	}

	bool ModifierSystem::AdoptThread(uint32_t id, uint64_t ticket) {
		const auto it = mRuns.find(id);
		if (it == mRuns.end() || ticket == 0) {
			return false;
		}
		it->second.children.push_back(ticket);
		return true;
	}

	void ModifierSystem::ResetDuration(uint32_t id) {
		mManager.ResetDuration(id, mGame.GetTime());
		SendUpdated(id, true);
	}

	void ModifierSystem::Bind(uint32_t id) {
		mManager.Bind(id);
	}

	void ModifierSystem::LetGo(uint32_t id) {
		mManager.LetGo(id);
	}

	void ModifierSystem::SetStackCount(uint32_t id, uint32_t count) {
		mManager.SetStackCount(id, count);
		SendUpdated(id, false);
	}

	uint32_t ModifierSystem::AddAttributeChange(uint32_t object, uint8_t attribute, float value, AttributeOp op, uint32_t id) {
		const auto target = mGame.GetObjectManager().Get(object);
		if (!target) {
			return 0;
		}

		const auto handle = target->AddAttributeChange(attribute, value, op);

		// A modifier takes its changes with it when it ends, even if its script never does.
		if (auto it = mRuns.find(id); it != mRuns.end()) {
			it->second.changes.push_back({ target, handle });
		}
		return handle;
	}

	void ModifierSystem::RemoveAttributeChange(uint32_t object, uint32_t handle, uint32_t id) {
		const auto target = mGame.GetObjectManager().Get(object);
		if (!target) {
			return;
		}

		target->RemoveAttributeChange(handle);

		if (auto it = mRuns.find(id); it != mRuns.end()) {
			std::erase_if(it->second.changes, [&target, handle](const auto& change) {
				return change.object.lock() == target && change.handle == handle;
			});
		}
	}

	const ModifierManager& ModifierSystem::GetManager() const {
		return mManager;
	}

	sol::object ModifierSystem::GetContext(uint32_t id, sol::this_state L) const {
		if (const auto it = mRuns.find(id); it != mRuns.end()) {
			return sol::make_object(L, it->second.context);
		}
		return sol::make_object(L, sol::lua_nil);
	}

	void ModifierSystem::Start(uint32_t id, sol::table context) {
		// The modifier this one replaced can end it from its deactivate script.
		const auto instance = mManager.Get(id);
		if (!instance) {
			return;
		}

		// Abilities have instance numbers too, and they can equal this id.
		context["instanceId"] = id;
		context["modifierId"] = id;
		context["endsWithTick"] = EndsWithTick(instance->spec);
		context["staysWhenIdle"] = StaysWhenIdle(instance->spec);
		mRuns[id].context = sol::main_table(context);

		if (const auto object = mGame.GetObjectManager().Get(instance->agent)) {
			mGame.SendModifierCreated(object, *instance);
		}

		// The thread stays with the modifier, because most ticks wait until they are stopped.
		auto& lua = mGame.GetLua();
		auto thread = lua.SpawnThread();

		mRuns[id].ticket = lua.TrackThread(thread);

		// Start waits one update before Tick (as the client does), so a Tick that dies before it
		// first waits fails on the next resume; that still counts as dying at start.
		thread->on_next_resume_failure([this, id] {
			if (const auto running = mManager.Get(id)) {
				Trace("failed", running->spec.guid, id, running->agent, running->initiator);
				mManager.MarkForDelete(id);
			}
		});

		sol::state_view state(lua.GetState());
		const bool started = thread->call<void>(state["ModifierApi"]["Start"], context);

		// A script that dies at start would otherwise hold the modifier, doing nothing, for its
		// whole duration. It ends at the next update, so deactivate can undo what activate did.
		// Only the start is covered: a script that fails later, after waiting, keeps its duration.
		// Looked up again, because the script may already have ended it.
		const auto running = mManager.Get(id);
		if (running && !started) {
			Trace("failed", running->spec.guid, id, running->agent, running->initiator);
			mManager.MarkForDelete(id);
		} else if (const auto events = mGame.GetActionEvents(); running && events) {
			events->ModifierInstanceAdded(running->agent);
		}
	}

	void ModifierSystem::Stack(uint32_t id) {
		const auto it = mRuns.find(id);
		if (it == mRuns.end()) {
			return;
		}

		// A script that handles the event counts for itself, and most keep to the limit that way.
		if (!CallScript("Stack", sol::table(it->second.context))) {
			const auto instance = mManager.Get(id);
			mManager.SetStackCount(id, instance->stackCount + 1);
			ResetDuration(id);
		}
	}

	void ModifierSystem::Finish(uint32_t id) {
		// A deactivate script can end its own modifier again (an event it raises, its agent's death).
		if (!mFinishing.insert(id).second) {
			return;
		}
		struct Done {
			std::unordered_set<uint32_t>& finishing;
			uint32_t id;
			~Done() { finishing.erase(id); }
		} done { mFinishing, id };

		const auto it = mRuns.find(id);
		if (it == mRuns.end()) {
			mManager.Remove(id);
			return;
		}

		// A deactivate script that asks for this modifier again must not find the one that is ending.
		mManager.MarkForDelete(id);

		// Moved out first: deactivate scripts can request and end other modifiers.
		auto run = std::move(it->second);
		mRuns.erase(it);

		// Threads that have already finished have given their tickets back, so stopping them does nothing.
		auto& lua = mGame.GetLua();
		lua.StopThread(run.ticket);
		for (const auto child : run.children) {
			lua.StopThread(child);
		}

		const auto instance = mManager.Get(id);
		const auto agent = instance ? instance->agent : 0;
		const auto guid = instance ? instance->spec.guid : 0;
		Trace("ended", guid, id, agent, instance ? instance->initiator : 0);

		// Kept while deactivating, so the script finds its context and can take off its own changes.
		// Anything it adds then ends with it too, though no game script does that.
		auto& ending = mRuns[id];
		ending.context = run.context;
		ending.changes = std::move(run.changes);
		CallScript("Stop", sol::table(run.context));

		for (const auto& change : mRuns[id].changes) {
			if (const auto object = change.object.lock()) {
				object->RemoveAttributeChange(change.handle);
			}
		}
		mRuns.erase(id);

		const auto object = mGame.GetObjectManager().Get(agent);
		if (object) {
			mGame.SendModifierDeleted(object, id);
		}
		mManager.Remove(id);

		// Last, and in this order, as in the client (0x9e11f0). An agent on its way out hears nothing:
		// its other modifiers are ending with it.
		auto* events = mGame.GetActionEvents();
		if (!events || !object || object->IsMarkedForDeletion()) {
			return;
		}
		events->ModifierInstanceRemoved(agent, id);
		// Only when no other modifier of that GUID is left. One marked to end still counts: it sends the
		// event itself when it goes, so two of a GUID ending in one frame send it once.
		if (!mManager.HasAny(agent, guid)) {
			events->LostModifierOfType(agent, guid);
		}
	}

	void ModifierSystem::DeliverEvent(uint32_t agent, const sol::table& data) {
		const auto type = data.get_or<uint32_t>("eventType", 0);

		// A copy of the ids, because handlers can start and end modifiers.
		for (const uint32_t id : mManager.GetAll(agent)) {
			const auto it = mRuns.find(id);
			if (it == mRuns.end()) {
				continue;
			}

			// The same test ModifierApi.HandleEvent makes, here so a modifier that doesn't listen costs
			// no Lua thread. Read on every event, because a script can change its handledEvents.
			sol::table context(it->second.context);
			if (!Listens(context, type)) {
				continue;
			}

			CallScript("HandleEvent", context, data);
			if (context.get_or("endsByEvent", false)) {
				EndByEvent(id);
			}
		}
	}

	bool ModifierSystem::HasListener(uint32_t agent, uint32_t eventType) const {
		return std::ranges::any_of(mManager.GetAll(agent), [&](uint32_t id) {
			const auto run = mRuns.find(id);
			return run != mRuns.end() && Listens(sol::table(run->second.context), eventType);
		});
	}

	bool ModifierSystem::IsImmuneToDamage(uint32_t agent, uint32_t damageType, uint32_t descriptors, const glm::vec3& towardsAttacker) {
		const std::array<double, 5> hit { double(damageType), double(descriptors), towardsAttacker.x, towardsAttacker.y, towardsAttacker.z };
		return std::ranges::any_of(mManager.GetAll(agent), [&](uint32_t id) {
			// Some answer 1 instead of true.
			const auto answer = Ask(id, "ImmuneToDamage", hit);
			return answer.valid() && !(answer.is<bool>() && !answer.as<bool>());
		});
	}

	float ModifierSystem::AbsorbDamage(uint32_t agent, float damage, const glm::vec3& towardsAttacker) {
		for (const uint32_t id : mManager.GetAll(agent)) {
			if (damage <= 0) {
				break;
			}
			const auto answer = Ask(id, "AbsorbDamage", { damage, towardsAttacker.x, towardsAttacker.y, towardsAttacker.z, 0 });
			if (answer.is<float>()) {
				damage = std::clamp(answer.as<float>(), 0.f, damage);
			}
		}
		return damage;
	}

	sol::object ModifierSystem::Ask(uint32_t id, const char* function, const std::array<double, 5>& arguments) {
		const auto it = mRuns.find(id);
		if (it == mRuns.end()) {
			return sol::lua_nil;
		}
		sol::table context(it->second.context);
		const sol::optional<sol::table> script = context["ability"];
		if (!script || !(*script)[function].is<sol::function>()) {
			return sol::lua_nil;
		}

		sol::state_view state(mGame.GetLua().GetState());
		sol::table question = state.create_table();
		question["name"] = function;
		for (size_t i = 0; i < arguments.size(); ++i) {
			question[i + 1] = arguments[i];
		}
		context["answer"] = sol::lua_nil;
		CallScript("Answer", context, question);
		return context["answer"];
	}

	bool ModifierSystem::Listens(const sol::table& context, uint32_t type) {
		const sol::optional<sol::table> script = context["ability"];
		if (!script || type == 0) {
			return false;
		}

		// nBit works on doubles, so a flag set can come back negative; the low 32 bits are the flags.
		const auto flags = static_cast<uint32_t>(static_cast<int64_t>(script->get_or<double>("handledEvents", 0)));
		return (flags & type) != 0;
	}

	void ModifierSystem::EndByEvent(uint32_t id) {
		const auto it = mRuns.find(id);
		if (it == mRuns.end()) {
			return;
		}

		// Already ending (deferred, or inside its own Deactivate): ending it again would run Deactivate
		// and send ModifierDeleted twice.
		const auto instance = mManager.Get(id);
		if (!instance || instance->markedForDelete) {
			return;
		}
		Trace("ending-on-event", instance->spec.guid, id, instance->agent, instance->initiator);
		End(id);
	}

	void ModifierSystem::End(uint32_t id) {
		const auto it = mRuns.find(id);
		if (it == mRuns.end()) {
			return;
		}

		// A thread cannot be stopped while it runs, so a modifier that sent the event to its own
		// agent ends at the next update instead, as the client defers an instance it is inside
		// (0x9dea20 sets +0x165). Otherwise it ends now (0x9e11f0).
		const auto& lua = mGame.GetLua();
		bool running = lua.IsThreadExecuting(it->second.ticket);
		for (const auto child : it->second.children) {
			running = running || lua.IsThreadExecuting(child);
		}

		if (running) {
			mManager.MarkForDelete(id);
		} else {
			Finish(id);
		}
	}

	bool ModifierSystem::CallScript(const char* function, sol::table context, sol::object argument) {
		auto& lua = mGame.GetLua();

		sol::state_view state(lua.GetState());
		sol::function script = state["ModifierApi"][function];

		// The result travels through the context, because the thread may yield or go back to the pool.
		context["handled"] = false;
		lua.SpawnThread()->call<void>(script, context, argument);
		return context.get_or("handled", false);
	}

	void ModifierSystem::Trace(const char* what, uint32_t guid, uint32_t id, uint32_t agent, uint32_t initiator) {
		mGame.GetLua().Trace(std::string("MODIFIER ") + what + " guid=" + std::to_string(guid) + " id=" + std::to_string(id) +
			" agent=" + std::to_string(agent) + " initiator=" + std::to_string(initiator));
	}

	void ModifierSystem::SendUpdated(uint32_t id, bool restarted) {
		const auto instance = mManager.Get(id);
		if (!instance) {
			return;
		}

		if (const auto object = mGame.GetObjectManager().Get(instance->agent)) {
			mGame.SendModifierUpdated(object, *instance, restarted);
		}
	}
}
