
// Include
#include "itemroller.h"
#include "abilityitems.h"
#include "hiddenweapons.h"
#include "databalance.h"
#include "itemvalues.h"

#include "sporenet/partprice.h"
#include "utils/functions.h"

#include <pugixml.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string_view>

// Game
namespace {
	using Game::ItemPiece;

	std::vector<std::string> ReadNames(const pugi::xml_node& list) {
		std::vector<std::string> names;
		for (const auto& entry : list.children("entry")) {
			if (std::string name = entry.child("name").text().as_string(); !name.empty()) {
				std::ranges::transform(name, name.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
				names.push_back(std::move(name));
			}
		}
		return names;
	}

	// The add-ons' files name a value "aoeResistance%", and a tag cannot have that sign.
	bool ReadDocument(const std::filesystem::path& path, pugi::xml_document& document) {
		std::ifstream file(path, std::ios::binary);
		std::string text { std::istreambuf_iterator<char>(file), {} };
		std::erase(text, '%');
		return document.load_string(text.c_str());
	}

	// Each folder is a table, with a file for each piece: loot<kind>, <kind>Id.
	std::vector<ItemPiece> ReadPieces(const std::string& kind) {
		std::vector<ItemPiece> pieces;
		const std::filesystem::path folder = "data/serverdata/loot" + kind;
		std::error_code error;
		for (const auto& file : std::filesystem::directory_iterator(folder, error)) {
			pugi::xml_document document;
			if (!ReadDocument(file.path(), document)) {
				std::cout << "Cannot read " << file.path() << std::endl;
				continue;
			}
			const auto node = document.child(("loot" + kind).c_str());
			ItemPiece piece;
			piece.id = static_cast<uint16_t>(node.child((kind + "Id").c_str()).text().as_uint());
			piece.minLevel = node.child("minLevel").text().as_uint();
			piece.maxLevel = node.child("maxLevel").text().as_uint();
			piece.isUnique = node.child("isUnique").text().as_bool();
			piece.isBasic = node.child("isBasic").text().as_bool();
			piece.scienceTypes = ReadNames(node.child("scienceTypes"));
			piece.classTypes = ReadNames(node.child("classTypes"));
			piece.pictureKey = node.child((kind + "PngKey").c_str()).text().as_string();
			piece.partTypes = ReadNames(node.child("partTypes"));
			if (std::string type = node.child((kind + "PartType").c_str()).text().as_string(); !type.empty()) {
				std::ranges::transform(type, type.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
				piece.partTypes.push_back(std::move(type));
			}
			if (kind == "suffix") {
				Game::DataBalance::ApplyToSuffix(piece.id, node);
			}
			piece.values = Game::ReadItemValues(node);
			pieces.push_back(std::move(piece));
		}
		if (pieces.empty()) {
			std::cout << "No items in " << folder << std::endl;
		}
		// The same order on every machine.
		std::ranges::sort(pieces, {}, &ItemPiece::id);
		return pieces;
	}

	// The types of parts and the first difficulty (1 for 1-1) each drops at: minDropLevel of LootPreferences.
	// All types are as likely as each other there, and so are all sciences.
	struct PartType {
		std::string_view name;
		uint32_t firstDifficulty;
	};

	constexpr std::string_view weaponType = "weapon";
	constexpr std::array<PartType, 6> partTypes {{
		{ "defense", 1 }, { "offense", 1 }, { "utility", 1 }, { weaponType, 1 }, { "foot", 9 }, { "grasper", 17 }
	}};
	constexpr std::array<const char*, 5> sciences { "bio", "cyber", "plasma", "chrono", "necro" };

	bool ShareAny(const std::vector<std::string>& some, const std::vector<std::string>& others) {
		return std::ranges::any_of(some, [&](const std::string& name) {
			return std::ranges::any_of(others, [&](const std::string& other) { return other.ends_with(name) || name.ends_with(other); });
		});
	}
}

namespace Game {
	ItemSlot GetItemSlot(const ItemPiece& piece) {
		using namespace std::literals;
		constexpr std::array slots {
			std::pair("offense"sv, ItemSlot::Offense), std::pair("defense"sv, ItemSlot::Defense), std::pair("utility"sv, ItemSlot::Utility),
			std::pair("weapon"sv, ItemSlot::Weapon), std::pair("grasper"sv, ItemSlot::Hand), std::pair("foot"sv, ItemSlot::Foot)
		};
		for (const auto& [name, slot] : slots) {
			if (std::ranges::find(piece.partTypes, name) != piece.partTypes.end()) {
				return slot;
			}
		}
		return ItemSlot::Offense;
	}

	bool ItemPiece::FitsLevel(uint32_t level) const {
		return level >= minLevel && level <= maxLevel;
	}

	bool ItemPiece::Improves(const ItemPiece& part) const {
		return (partTypes.empty() || ShareAny(partTypes, part.partTypes)) && ShareAny(scienceTypes, part.scienceTypes);
	}

	const ItemTables& ItemTables::Instance() {
		static const ItemTables tables = [] {
			ItemTables read { ReadPieces("rigblock"), ReadPieces("prefix"), ReadPieces("suffix") };
			HiddenWeapons::Offer(read.parts);
			AbilityItems::Add(read.suffixes);
			return read;
		}();
		return tables;
	}

	const ItemPiece* ItemTables::Find(const std::vector<ItemPiece>& pieces, uint16_t id) {
		const auto place = std::ranges::lower_bound(pieces, id, {}, &ItemPiece::id);
		return place != pieces.end() && place->id == id ? &*place : nullptr;
	}

	ItemRoller::ItemRoller(const ItemTables& tables, Random random, bool hasNewItems) :
		mTables(tables), mRandom(std::move(random)), mHasNewItems(hasNewItems) {}

	std::optional<RolledItem> ItemRoller::Roll(uint32_t difficulty, uint32_t level, SporeNet::PartRarity rarity) const {
		const bool isUnique = rarity >= SporeNet::PartRarity::Unique;
		// The tutorial (0) has the types of 1-1.
		const auto type = PickType(std::max(difficulty, 1u));
		// Weapons are of any science, and so is everything on 1-1.
		const bool isAnyScience = type == weaponType || difficulty <= 1;
		const std::vector<std::string> science { isAnyScience ? "" : sciences[mRandom(sciences.size())] };

		const auto* part = PickOne(mTables.parts, [&](const ItemPiece& piece) {
			return piece.isUnique == isUnique && piece.FitsLevel(level) && ShareAny(piece.partTypes, { std::string(type) })
				&& (isAnyScience || ShareAny(piece.scienceTypes, science));
		});
		return part ? Improve(*part, level, rarity) : std::nullopt;
	}

	std::optional<RolledItem> ItemRoller::RollFor(uint16_t part, uint32_t level, SporeNet::PartRarity rarity) const {
		const auto* piece = ItemTables::Find(mTables.parts, part);
		const bool fits = piece && piece->FitsLevel(level) && piece->isUnique == (rarity >= SporeNet::PartRarity::Unique);
		return fits ? Improve(*piece, level, rarity) : std::nullopt;
	}

	std::optional<RolledItem> ItemRoller::RollNamed(uint16_t suffix, uint32_t level, SporeNet::PartRarity rarity) const {
		const auto* name = ItemTables::Find(mTables.suffixes, suffix);
		if (!name || !name->isUnique || !name->FitsLevel(level) || rarity < SporeNet::PartRarity::Unique) {
			return std::nullopt;
		}
		const auto* part = PickOne(mTables.parts, [&](const ItemPiece& piece) {
			const bool suitsClass = name->classTypes.empty() || piece.classTypes.empty() || ShareAny(name->classTypes, piece.classTypes);
			return piece.isUnique && piece.FitsLevel(level) && name->Improves(piece) && suitsClass;
		});
		return part ? Improve(*part, level, rarity, name) : std::nullopt;
	}

	std::optional<RolledItem> ItemRoller::Improve(const ItemPiece& part, uint32_t level, SporeNet::PartRarity rarity, const ItemPiece* suffix) const {
		using SporeNet::PartRarity;

		const bool isUnique = part.isUnique;
		RolledItem item { .part = part.id, .level = level, .price = SporeNet::PriceOfLevel(level), .rarity = rarity };

		const auto improves = [&](const ItemPiece& piece) { return piece.FitsLevel(level) && piece.Improves(part); };
		if (!suffix) {
			suffix = PickOne(mTables.suffixes, [&](const ItemPiece& piece) {
				return piece.isUnique == isUnique && (rarity != PartRarity::Basic || piece.isBasic) && (mHasNewItems || !piece.isNew) && improves(piece);
			});
		}
		if (!suffix) {
			return std::nullopt;
		}
		item.suffix = suffix->id;

		const bool isEpic = rarity == PartRarity::Epic || rarity == PartRarity::EpicUnique;
		if (isEpic || rarity == PartRarity::Rare || rarity == PartRarity::RareUnique) {
			const auto* first = PickOne(mTables.prefixes, improves);
			if (!first) {
				return std::nullopt;
			}
			item.prefix = first->id;
			if (isEpic) {
				if (const auto* second = PickOne(mTables.prefixes, [&](const ItemPiece& piece) { return &piece != first && improves(piece); })) {
					item.secondPrefix = second->id;
				}
			}
		}
		return item;
	}

	bool ItemRoller::Makes(ItemSlot slot, uint32_t difficulty) {
		return std::ranges::any_of(partTypes, [&](const PartType& type) {
			return difficulty >= type.firstDifficulty && GetItemSlot({ .partTypes = { std::string(type.name) } }) == slot;
		});
	}

	std::string_view ItemRoller::PickType(uint32_t difficulty) const {
		std::vector<std::string_view> types;
		for (const auto& [name, firstDifficulty] : partTypes) {
			if (difficulty >= firstDifficulty) {
				types.push_back(name);
			}
		}
		return types.empty() ? weaponType : types[mRandom(types.size())];
	}

	const ItemPiece* ItemRoller::PickOne(const std::vector<ItemPiece>& pieces, const Pick& fits) const {
		std::vector<const ItemPiece*> candidates;
		for (const auto& piece : pieces) {
			if (fits(piece)) {
				candidates.push_back(&piece);
			}
		}
		return candidates.empty() ? nullptr : candidates[mRandom(candidates.size())];
	}
}
