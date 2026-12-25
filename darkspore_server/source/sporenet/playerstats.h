
#ifndef _SPORENET_PLAYERSTATS_HEADER
#define _SPORENET_PLAYERSTATS_HEADER

// Include
#include <cstdint>
#include <pugixml.hpp>
#include <string>

// SporeNet
namespace SporeNet {
	// CombatTotals
	struct CombatTotals {
		uint64_t seconds = 0;
		uint64_t deaths = 0;

		double damageDealt = 0;
		double damageTaken = 0;
		double damageMax = 0; // The biggest single hit
		double healing = 0;
		double healingReceived = 0;
		double healingMax = 0;

		void Hit(double amount);
		void Heal(double amount);
		void Add(const CombatTotals& more);
	};

	// PlayerStats
	// What a player did in all levels so far, as the game's profile page lists it.
	struct PlayerStats {
		CombatTotals pve;
		uint64_t minionKills = 0;
		uint64_t specialKills = 0;
		uint64_t bossKills = 0;

		CombatTotals pvp;
		uint64_t wins = 0;
		uint64_t losses = 0;
		uint64_t playerKills = 0;

		void Add(const PlayerStats& more);

		// In the player's save
		void Read(const pugi::xml_node& user);
		void Write(pugi::xml_node& user) const;

		// For the page, which shows every value as it is written, in this order.
		void WriteProfile(pugi::xml_node& stats, uint32_t xp) const;

		static std::string PlayTime(uint64_t seconds);
		// Without a second number it is the first one, as nothing can be divided by 0.
		static std::string Ratio(uint64_t first, uint64_t second);
	};
}

#endif
