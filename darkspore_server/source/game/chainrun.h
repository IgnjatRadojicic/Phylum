
#ifndef _GAME_CHAINRUN_HEADER
#define _GAME_CHAINRUN_HEADER

// Include
#include "earnings.h"
#include "objectives.h"

#include "raknet/planetdata.h"

#include <array>
#include <cstdint>

// Game
namespace Game {
	// ChainRun
	// The planets since the ship. Each one more makes the reward better, and a lost one loses it all.
	class ChainRun {
		public:
			using Medals = std::array<MedalCount, 4>;
			using Players = std::array<RakNet::PlanetData, 4>;

			void Add(const Medals& medals, const Players& deeds, const PlayerEarnings& earnings);

			uint8_t GetPlanets() const { return mPlanets; }
			const Medals& GetMedals() const { return mMedals; }
			const Players& GetDeeds() const { return mDeeds; }
			const PlayerEarnings& GetEarnings() const { return mEarnings; }

			// How many planets the ship flies to before it has to go home. The account's fuel tanks.
			static uint8_t MostPlanets(uint32_t fuelTanks);

			// Whether a ship that flies to that many goes on from here.
			bool CanFlyOn(uint32_t mostPlanets) const;

		private:
			// The last upgrade: "chain unlimited Darkspore Threat levels". The client lets a run go on at 5 (0x529726).
			static constexpr uint8_t unlimited = 5;

			uint8_t mPlanets = 0;
			Medals mMedals {};
			Players mDeeds {};
			PlayerEarnings mEarnings {};
	};
}

#endif
