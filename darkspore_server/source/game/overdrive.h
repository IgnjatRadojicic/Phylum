
#ifndef _GAME_OVERDRIVE_HEADER
#define _GAME_OVERDRIVE_HEADER

// Game
namespace Game {
	// Overdrive
	// A player's Overdrive bar: it fills from kills, and once full the player can start it. It then
	// drains until it is empty. The effects on the hero are the game's OverdriveModifier.
	class Overdrive {
		public:
			// From the game's tuning file 0x3b01d7f6 (ServerData.package): properties 0xee25ee0b and
			// 0xd549e2e3, which the client loads at 0x9cf190. An Overdrive lasts 6 seconds.
			static constexpr float Capacity = 420.f;
			static constexpr float DrainPerSecond = 70.f;

			float GetEnergy() const;
			bool IsActive() const;

			// A new player's stays locked until 2-1, which opens it with a full bar (client 0xa05180).
			void Lock();
			void Unlock();
			bool IsLocked() const;

			// Open, full and not running yet (client 0x9c29f0).
			bool CanStart() const;
			bool Start();

			// Adds energy, more of it with the hero's OverdriveBuildup. Also while it runs, which makes
			// it last longer: the game's modifier raises OverdriveBuildup by 1.5 for that.
			void AddCharge(float energy, float buildup);
			void Fill();

			// Takes away what the time costs, less of it with the hero's OverdriveDuration. True when
			// this emptied the bar, which ends the Overdrive.
			bool Drain(float seconds, float durationIncrease);

			// Ends it at once and empties the bar.
			void Stop();

		private:
			float mEnergy = 0.f;
			bool mActive = false;
			bool mIsLocked = false;
	};
}

#endif
