
// Include
#include "scriptvariants.h"

// Game
namespace Game {
	const char* const scriptVariants = R"lua(
		-- values[name] sets numbers when a script registers, functions[name] changes what it does once all are loaded.
		ScriptVariants = { values = {}, functions = {} }

		-- The scripts have pairs of values, the second for the arena it seems (stuns take half as long). Ranks above 2 would all read it.
		function ScriptVariants.eightRanks(script, names)
			for _, name in ipairs(names) do
				local pair = script[name]
				if type(pair) == "table" and #pair == 2 then
					script[name] = { pair[1], pair[2], pair[1], pair[2], pair[1], pair[2], pair[1], pair[2] }
				end
			end
		end

		-- The values of ranks 5 to 8, behind the first four
		function ScriptVariants.lastRanks(script, name, five, six, seven, eight)
			local pair = script[name]
			script[name] = { pair[1], pair[2], pair[1], pair[2], five, six, seven, eight }
		end

		-- The same ability with some things different, for values that a script reads without a rank.
		function ScriptVariants.variantOf(ability, changes)
			return setmetatable(changes, { __index = ability })
		end

		-- An effect of the new items. The game has none of these: the launcher's package gives it each, with the look of the usual one
		-- beside it or a similar one (NewItems/items.json).
		function ScriptVariants.look(name)
			return name and nUtil.GetAsset(name .. ".ServerEventDef")
		end

		-- What ranks 5 and 7 show in place of the usual effect. The scripts read one effect for all ranks.
		function ScriptVariants.lastLooks(script, name, five, seven)
			local usual, first, second = script[name], ScriptVariants.look(five), ScriptVariants.look(seven)
			local changed, rest = {}, nil
			for key, value in pairs(getmetatable(script) or {}) do
				changed[key] = value
			end
			rest = changed.__index
			changed.__index = function(own, key)
				if key == name then
					local rank = nAbility.GetRank()
					return rank >= 7 and second or (rank == 5 or rank == 6) and first or usual
				elseif type(rest) == "function" then
					return rest(own, key)
				end
				return rest and rest[key]
			end
			script[name] = nil
			setmetatable(script, changed)
		end

		-- The newest effect of this kind (nDescriptors) on someone: the one that began last. One that is renewed begins again.
		function ScriptVariants.latest(object, descriptor)
			local newest, start
			for _, id in ipairs(nModifier.GetModifiersMatchingDescriptor(object, descriptor)) do
				local began = ModifierEngine.GetStart(id)
				if not newest or began > start or (began == start and id > newest) then
					newest, start = id, began
				end
			end
			return newest
		end

		function ScriptVariants.OnRegister(name, script)
			if ScriptVariants.values[name] then
				ScriptVariants.values[name](script)
			end
		end

		function ScriptVariants.OnLoaded()
			for name, change in pairs(ScriptVariants.functions) do
				local script = nModifier.registered[nUtil.SPID(name)]
				if script then
					change(script)
				end
			end
		end
	)lua";
}
