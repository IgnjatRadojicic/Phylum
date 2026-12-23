#ifndef _GAME_EFFECTLIST_HEADER
#define _GAME_EFFECTLIST_HEADER

// Include
#include <cstdint>
#include <deque>
#include <map>
#include <vector>

// Game
namespace Game {
	// EffectList
	class EffectList {
		public:
			// A lasting effect keeps its index until it is removed.
			uint8_t Add(uint32_t effect);

			// Nothing tells the server when a one-shot effect has played out, so once every index is taken
			// the oldest one-shot gives up its own.
			uint8_t AddOneShot(uint32_t effect);

			uint8_t Remove(uint32_t effect);
			bool RemoveByIndex(uint8_t index);

		private:
			uint8_t GetOpenIndex();
			void FreeIndex(uint8_t index);

		private:
			std::map<uint32_t, std::vector<uint8_t>> mIndexesByEffect;

			std::vector<uint8_t> mOpenIndexes;
			std::vector<uint8_t> mUsedIndexes;
			std::deque<uint8_t> mOneShotIndexes; // Oldest first
	};
}

#endif
