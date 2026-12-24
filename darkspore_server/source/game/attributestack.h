
#ifndef _GAME_ATTRIBUTESTACK_HEADER
#define _GAME_ATTRIBUTESTACK_HEADER

// Include
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

// Game
namespace Game {
	// AttributeOp
	// The values of the game's nAttributeOp table.
	enum class AttributeOp : uint8_t {
		Add = 1,
		PercentChange,
		Clamp,
		AddBest,
		PercentChangeBest
	};

	// AttributeStack
	// Holds one object's attributes as they are by themselves, and the changes scripts make to them. It works out
	// the values in the client's order (0x9e2680): ((base + adds) * (1 + percents) + best add) * (1 + best percent),
	// then the lowest clamp. A best change below 0 does nothing there.
	class AttributeStack {
		public:
			uint32_t Add(uint8_t attribute, float value, AttributeOp op);

			// Returns the attribute that changed, or nothing if the handle is unknown.
			std::optional<uint8_t> Remove(uint32_t handle);

			bool Has(uint8_t attribute) const;

			void SetBase(uint8_t attribute, float value);
			float GetBase(uint8_t attribute) const;

			float Resolve(uint8_t attribute) const;

		private:
			struct Change {
				uint32_t handle = 0;
				float value = 0;
				AttributeOp op = AttributeOp::Add;
			};

			struct Entry {
				float base = 0;
				std::vector<Change> changes;
			};

			std::map<uint8_t, Entry> mEntries;
			uint32_t mNextHandle = 1;
	};

	// Script attribute numbers keep the game's original order. AttributeType leaves out the ones
	// the client does not see, so numbers from 74 upwards differ.
	uint8_t AttributeFromScript(uint8_t scriptAttribute);
}

#endif
