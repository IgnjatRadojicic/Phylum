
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

		-- The last effect of this kind (nDescriptors) that came upon someone. Numbers of modifiers only go up.
		function ScriptVariants.latest(object, descriptor)
			local last
			for _, id in ipairs(nModifier.GetModifiersMatchingDescriptor(object, descriptor)) do
				if not last or id > last then
					last = id
				end
			end
			return last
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
