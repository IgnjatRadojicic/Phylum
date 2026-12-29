
#ifndef _GAME_GAMBITORDER_HEADER
#define _GAME_GAMBITORDER_HEADER

// Include
#include <utility>

// Game
namespace Game {
	// GambitOrder
	// What a prioritized list does with each gambit that can go, first to last. One in reach is cast. One out of reach
	// would have the agent walk up first, and an attack further down that reaches already goes before that walk: Polaris
	// opens with her seekers from afar though her push comes first (seen in a video of the original), and the Botanical
	// Tunneler digs towards a hero its nova does not reach. The abilities an agent walks up for (shouldPursue: melee
	// attacks and the bosses' poses) wait their turn, or a boss would pose at whoever keeps away from it.
	class GambitOrder {
		public:
			enum class Verdict { Cast, WalkUp, Skip };

			Verdict Judge(bool inReach, bool shouldPursue) {
				if (inReach) {
					return mWalksUp && shouldPursue ? Verdict::Skip : Verdict::Cast;
				}
				return std::exchange(mWalksUp, true) ? Verdict::Skip : Verdict::WalkUp;
			}

		private:
			bool mWalksUp = false;
	};
}

#endif
