
// Include
#include "shipupgrades.h"

#include <algorithm>
#include <array>

// SporeNet
namespace {
	using SporeNet::Account;

	enum class UpgradeKind : uint8_t { Crystals, CrystalDiagonals, Planets, Inventory, Squads, ArenaSquads, Stats, Details };

	struct Upgrade {
		uint32_t id, before, cost, level;
		UpgradeKind kind;
		uint32_t value;
	};

	// All of UnlocksTuning. The installer's parser gets this file wrong, so it is not read from there.
	constexpr std::array<Upgrade, 48> upgrades {{
		{ 1, 0, 2000, 11, UpgradeKind::Crystals, 4 }, { 2, 1, 6000, 18, UpgradeKind::Crystals, 5 },
		{ 3, 2, 16000, 25, UpgradeKind::Crystals, 6 }, { 4, 3, 30000, 31, UpgradeKind::Crystals, 7 },
		{ 5, 4, 80000, 37, UpgradeKind::Crystals, 8 }, { 6, 5, 150000, 44, UpgradeKind::Crystals, 9 },
		{ 7, 6, 300000, 50, UpgradeKind::CrystalDiagonals, 1 }, { 8, 0, 200, 4, UpgradeKind::Stats, 1 },
		{ 9, 8, 350, 7, UpgradeKind::Stats, 2 }, { 10, 9, 500, 10, UpgradeKind::Stats, 3 },
		{ 11, 10, 700, 12, UpgradeKind::Stats, 4 }, { 12, 11, 900, 14, UpgradeKind::Stats, 5 },
		{ 13, 12, 1200, 16, UpgradeKind::Stats, 6 }, { 14, 13, 1600, 19, UpgradeKind::Stats, 7 },
		{ 15, 14, 4000, 23, UpgradeKind::Stats, 8 }, { 16, 15, 8000, 26, UpgradeKind::Stats, 9 },
		{ 17, 16, 13000, 29, UpgradeKind::Stats, 10 }, { 18, 17, 19000, 32, UpgradeKind::Stats, 11 },
		{ 19, 18, 29000, 35, UpgradeKind::Stats, 12 }, { 20, 19, 42000, 39, UpgradeKind::Stats, 13 },
		{ 21, 20, 57000, 43, UpgradeKind::Stats, 14 }, { 22, 21, 76000, 47, UpgradeKind::Stats, 15 },
		{ 23, 22, 100000, 51, UpgradeKind::Stats, 16 }, { 24, 23, 160000, 55, UpgradeKind::Stats, 17 },
		{ 25, 24, 250000, 59, UpgradeKind::Stats, 18 }, { 49, 0, 200, 13, UpgradeKind::Inventory, 210 },
		{ 50, 49, 600, 17, UpgradeKind::Inventory, 240 }, { 51, 50, 1200, 20, UpgradeKind::Inventory, 270 },
		{ 26, 51, 5000, 24, UpgradeKind::Inventory, 300 }, { 27, 26, 25000, 28, UpgradeKind::Inventory, 330 },
		{ 28, 27, 50000, 34, UpgradeKind::Inventory, 360 }, { 29, 28, 100000, 40, UpgradeKind::Inventory, 390 },
		{ 30, 29, 200000, 46, UpgradeKind::Inventory, 420 }, { 31, 30, 400000, 52, UpgradeKind::Inventory, 450 },
		{ 32, 31, 1000000, 60, UpgradeKind::Inventory, 480 }, { 33, 32, 2500000, 70, UpgradeKind::Inventory, 510 },
		{ 34, 33, 5000000, 80, UpgradeKind::Inventory, 540 }, { 35, 34, 10000000, 90, UpgradeKind::Inventory, 570 },
		{ 52, 35, 20000000, 100, UpgradeKind::Inventory, 600 }, { 36, 0, 500, 6, UpgradeKind::Squads, 2 },
		{ 37, 36, 4000, 15, UpgradeKind::Squads, 3 }, { 38, 0, 0, 10, UpgradeKind::ArenaSquads, 1 },
		{ 42, 0, 400, 9, UpgradeKind::Planets, 3 }, { 43, 42, 1200, 13, UpgradeKind::Planets, 4 },
		{ 44, 43, 4000, 30, UpgradeKind::Planets, 5 }, { 46, 0, 1000, 21, UpgradeKind::Details, 4 },
		{ 47, 46, 5000, 33, UpgradeKind::Details, 5 }, { 48, 47, 10000, 38, UpgradeKind::Details, 6 }
	}};

	const Upgrade* Find(uint32_t id) {
		const auto it = std::ranges::find(upgrades, id, &Upgrade::id);
		return it != upgrades.end() ? &*it : nullptr;
	}

	uint32_t& ValueOf(Account& account, UpgradeKind kind) {
		switch (kind) {
			case UpgradeKind::Crystals: return account.unlockCatalysts;
			case UpgradeKind::CrystalDiagonals: return account.unlockDiagonalCatalysts;
			case UpgradeKind::Planets: return account.unlockFuelTanks;
			case UpgradeKind::Inventory: return account.unlockInventory;
			case UpgradeKind::Squads: return account.unlockPveDecks;
			case UpgradeKind::ArenaSquads: return account.unlockPvpDecks;
			case UpgradeKind::Stats: return account.unlockStats;
			default: return account.unlockEditorFlairSlots;
		}
	}

	bool Has(Account& account, const Upgrade& upgrade) {
		return ValueOf(account, upgrade.kind) >= upgrade.value;
	}
}

namespace SporeNet {
	bool ShipUpgrades::Buy(Account& account, uint32_t id) {
		const auto* upgrade = Find(id);
		if (!upgrade || Has(account, *upgrade) || account.level < upgrade->level || account.dna < upgrade->cost) {
			return false;
		}
		if (const auto* before = Find(upgrade->before); before && !Has(account, *before)) {
			return false;
		}

		account.dna -= upgrade->cost;
		ValueOf(account, upgrade->kind) = upgrade->value;
		if (upgrade->kind == UpgradeKind::Inventory) {
			account.unlockInventoryIdentify = upgrade->value;
		}
		return true;
	}
}
