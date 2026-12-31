
// Include
#include "scriptvariants.h"

// Game
namespace Game {
	const char* const scriptVariantsBio = R"lua(
		local values, functions = ScriptVariants.values, ScriptVariants.functions
		local eightRanks, lastRanks, variantOf = ScriptVariants.eightRanks, ScriptVariants.lastRanks, ScriptVariants.variantOf
		local look, lastLooks = ScriptVariants.look, ScriptVariants.lastLooks

		-- Arborus, Arboreal Might: rank 5 gives health and no damage, rank 7 more damage at once and fewer times.
		function values.ArborealMight(ability)
			eightRanks(ability, { "manaCost", "cooldown", "manaCoefficient" })
		end
		function values.ArborealMightModifier(might)
			eightRanks(might, { "duration", "damagePercentReduction", "nearbyDeathDistance" })
			lastRanks(might, "maxStackCount", 5, 2, 3, 1)
			lastRanks(might, "damagePercentBuff", 0, 0, 0.15, 0.33)
			might.healthPercentBuff = { 0, 0, 0, 0, 0.05, 0.1, 0, 0 }
		end

		function functions.ArborealMight(ability)
			lastLooks(ability, "effect", nil, "Arboreal_Might_Activate_Forever")
		end

		-- The health of rank 5 grows with each stack, as the damage does.
		function functions.ArborealMightModifier(might)
			lastLooks(might, "buffEffect", "status_enraged_heal")
			local start, handle = might[nAbilityFns.Activate], might[nAbilityFns.HandleEvent]
			local function giveHealth(stacks)
				local own, agent = nThreadData.GetPrivateTable(), nAbility.GetAgentID()
				local share = nAbility.GetRankedValue(might.healthPercentBuff)
				if share > 0 and own.healthStacks ~= stacks then
					if own.healthMod then
						nAttribute.RemoveAttributeModifier(agent, own.healthMod)
					end
					own.healthMod = nAttribute.AddAttributeModifier(agent, nAttributeType.MaxHealth, share * stacks, nAttributeOp.kPercentChange)
					own.healthStacks = stacks
				end
			end

			might[nAbilityFns.Activate] = function()
				start()
				giveHealth(1)
			end
			might[nAbilityFns.HandleEvent] = function(event)
				local goesOn = handle(event)
				if nAbility.GetAbilityEventType(event) == nAbilityEventFlags.StackModifier then
					giveHealth(nModifier.GetMyStackCount())
				end
				return goesOn
			end
		end

		-- Tork, Sporogenesis: rank 5 reaches half as far again, rank 7 heals more for each debuff (see also ScriptBalance).
		function values.Sporogenesis(spores)
			eightRanks(spores, { "manaCost", "cooldown", "manaCoefficient", "hotTickAmount" })
			spores.cloudRadius = { 8, 8, 8, 8, 12, 12, 8, 8 }
			spores.hotPerDebuff = { 3, 3, 3, 3, 3, 3, 4, 4 }
		end

		function functions.Sporogenesis(spores)
			lastLooks(spores, "effect", "life_shroomtempest_sporogenesis_mod1_r12", "life_shroomtempest_sporogenesis_mod2_debuff")
		end

		-- Savage, Savage Ally: the beast of rank 5 has half as much health again and three quarters of the strength, that of rank 7
		-- hits a second enemy before it for half the damage. It stays what it was called as.
		function values.SummonBeast(summon)
			eightRanks(summon, { "manaCost", "cooldown", "range", "manaCoefficient", "duration" })
		end

		local called = {} -- The rank each beast was called with
		local healthy = look("life_briar_muzzle_pet_bonus_continuous") -- On the beast of rank 5 while it lives

		function functions.BeastPetPassive(passive)
			local live, die = passive[nAbilityFns.Tick], passive[nAbilityFns.Deactivate]
			local function isHealthy()
				local rank = called[nAbility.GetAgentID()] -- Not known yet when it has just come
				return rank == 5 or rank == 6
			end
			passive[nAbilityFns.Tick] = function()
				if isHealthy() then -- It was brought back
					nGameObject.AddEffect(nAbility.GetAgentID(), healthy)
				end
				live()
			end
			passive[nAbilityFns.Deactivate] = function()
				if isHealthy() then
					nGameObject.RemoveEffect(nAbility.GetAgentID(), healthy)
				end
				die()
			end
		end

		function functions.SummonBeast(summon)
			local done = summon[nAbilityFns.Deactivate]
			summon[nAbilityFns.Deactivate] = function()
				if done then
					done()
				end
				local savage, rank = nAbility.GetAgentID(), nAbility.GetRank()
				local tracker = nModifier.GetFirstModifierByGUID(savage, summon.tracker)
				local beast = tracker ~= kObjIDNone and nModifier.CallFunctionInContext(tracker, nModifier_Beast_Pet_Tracker.GetPet) or kObjIDNone
				if beast == kObjIDNone or called[beast] then
					return
				end
				called[beast] = rank
				if rank == 5 or rank == 6 then
					-- For as long as it lives, and not only until this cast is over (nAttribute.AddAttributeModifier)
					local function change(attribute, share)
						ModifierEngine.AddAttributeChange(beast, attribute, share, nAttributeOp.kPercentChange, 0)
					end
					change(nAttributeType.MaxHealth, 0.5)
					change(nAttributeType.Strength, -0.25)
					change(nAttributeType.Dexterity, -0.25)
					change(nAttributeType.Mind, -0.25)
					nGameObject.FullHealObject(beast)
					nGameObject.AddEffect(beast, healthy)
				end
			end
		end

		function functions.BeastSentinelPetAttack(bite)
			local attack, hit = bite[nAbilityFns.Tick], bite.OnHitTarget

			-- The template looks for the second enemy: the nearest in an arc before the beast.
			local cleave = variantOf(bite, { additionalTargets = 1, additionalTargetsRange = 6, additionalTargetsAngle = 180 })
			local share, isSecond = 0.5, false

			function cleave.OnHitTarget(target)
				isSecond = false
				return hit(target)
			end

			function cleave.GetAdditionalTargets(self) -- Asked after the first hit, and nothing waits from here to the second
				isSecond = true
				return self.additionalTargets
			end

			function cleave.GetDamage(self)
				local damage = bite.GetDamage(self)
				if isSecond then
					damage[1], damage[2] = damage[1] * share, damage[2] * share
				end
				return damage
			end

			bite[nAbilityFns.Tick] = function()
				if (called[nAbility.GetAgentID()] or 1) >= 7 then
					cleave:tick()
				else
					attack()
				end
			end
		end
	)lua";
}
