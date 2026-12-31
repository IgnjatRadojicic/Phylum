#ifndef _GAME_THREATLIST_HEADER
#define _GAME_THREATLIST_HEADER

// Include
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

// Game
namespace Game {
	// ThreatList
	// Whom an NPC fights, and how much it hates each. The client keeps the same list at +0x228 of its
	// agent data and adds to it at 0x9e4640. Only EA's server put it in order, so that the most hated
	// comes first is our reading.
	class ThreatList {
		public:
			// What seeing or being alerted to someone is worth (0xa22620, 0x9e4870).
			static constexpr float noticed = 5.f;

			// increase and decrease are the target's AggroIncrease and AggroDecrease.
			// Less than nothing takes threat away again, as the end of a taunt does. Who is on the list stays there.
			void Add(uint32_t target, float amount, float increase, float decrease);

			// The new target takes the old one's place, as when a player swaps heroes.
			void Replace(uint32_t from, uint32_t to);
			void RemoveIf(const std::function<bool(uint32_t)>& isGone);

			bool IsEmpty() const;
			bool Contains(uint32_t target) const;
			float Get(uint32_t target) const;

			// Most hated first; of equals, the one noticed first.
			std::vector<uint32_t> Ordered() const;

		private:
			struct Entry {
				uint32_t target = 0;
				float threat = 0;
			};

			const Entry* Find(uint32_t target) const;
			void Take(uint32_t target, float threat);

		private:
			std::vector<Entry> mEntries;
			std::unordered_map<uint32_t, uint32_t> mHeirs; // Who took whose place
	};
}

#endif
