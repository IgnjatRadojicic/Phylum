
// Include
#include "directorstate.h"

// Game
namespace Game {
	RakNet::cAIDirector DirectorState::Of(const EncounterSituation& situation) {
		RakNet::cAIDirector state;
		state.mbHordeSpawned = situation.wave > 0;
		state.mActiveHordeWaves = static_cast<int32_t>(situation.wave);
		state.mbBossComplete = situation.isWon;
		if (const auto& leader = situation.leader) {
			state.mBossId = leader->id;
			// Stays with a boss who is dead: his music ends by the flag for that.
			state.mbBossSpawned = !leader->isCaptain;
			state.mbCaptainSpawned = leader->isCaptain && leader->isUp;
		}
		return state;
	}
}
