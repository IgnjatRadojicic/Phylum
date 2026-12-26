
// Include
#include "profilepage.h"

#include "utils/functions.h"

#include <algorithm>
#include <format>

// SporeNet
namespace SporeNet {
	namespace {
		using utils::xml_add_text_node;

		// The page stops at an empty value.
		std::string OrNone(const std::string& text) { return text.empty() ? "0" : text; }

		void WriteItem(pugi::xml_node& parts, const ProfileItem& item) {
			constexpr std::array rarities { "basic", "uncommon", "rare", "epic", "unique", "rareunique", "epicunique" };
			auto node = parts.append_child("part");
			xml_add_text_node(node, "type_full", item.slot);
			xml_add_text_node(node, "is_flair", item.isDetail ? 1 : 0);
			xml_add_text_node(node, "stats", item.stats.empty() ? ";" : item.stats);
			xml_add_text_node(node, "cost", 0); // Read, and shown nowhere
			xml_add_text_node(node, "level", item.level);
			xml_add_text_node(node, "class_types_full", item.classTypes);
			xml_add_text_node(node, "science_types_full", item.scienceTypes);
			xml_add_text_node(node, "rarity_full", rarities[std::min<size_t>(item.rarity, rarities.size() - 1)]);
			xml_add_text_node(node, "rigblock_asset_id", item.rigblock);
			xml_add_text_node(node, "png_key", OrNone(item.picture));
			xml_add_text_node(node, "suffix_asset_id", item.suffix);
			xml_add_text_node(node, "prefix_asset_id", item.prefix);
			xml_add_text_node(node, "prefix_secondary_asset_id", item.secondPrefix);
			xml_add_text_node(node, "rarity", item.rarity + 1); // The client counts from one
			xml_add_text_node(node, "weapon_damage_modifier", item.weaponFactor);
		}

		void WriteHero(pugi::xml_node& creatures, const ProfileHero& hero) {
			auto node = creatures.append_child("creature");
			xml_add_text_node(node, "id", hero.id);
			xml_add_text_node(node, "name_locale_id", hero.nameKey);
			xml_add_text_node(node, "type_a", hero.type);
			xml_add_text_node(node, "class", hero.heroClass);
			xml_add_text_node(node, "gear_score", std::format("{:.0f}", hero.gearScore));
			xml_add_text_node(node, "item_points", hero.itemPoints);
			xml_add_text_node(node, "png_large_url", hero.largePicture);
			xml_add_text_node(node, "png_thumb_url", hero.smallPicture);
		}
	}

	void ProfilePage::WriteHeroes(pugi::xml_node& response, const std::vector<ProfileHero>& heroes) {
		auto creatures = response.append_child("creatures");
		for (const auto& hero : heroes) {
			WriteHero(creatures, hero);
		}
	}

	void ProfilePage::WriteSquad(pugi::xml_node& response, const std::string& name, const std::vector<ProfileHero>& heroes) {
		auto deck = response.append_child("decks").append_child("deck");
		utils::xml_add_text_node(deck, "name", name);
		WriteHeroes(deck, heroes);
	}

	void ProfilePage::WriteDetails(pugi::xml_node& response, const HeroDetails& details) {
		const auto& hero = details.hero;
		xml_add_text_node(response, "id", hero.id);
		xml_add_text_node(response, "name_locale_id", hero.nameKey);
		xml_add_text_node(response, "text_locale_id", details.descriptionKey);
		xml_add_text_node(response, "name", hero.nameKey);
		xml_add_text_node(response, "type_a", hero.type);
		xml_add_text_node(response, "class", hero.heroClass);
		xml_add_text_node(response, "creator_id", details.owner);
		xml_add_text_node(response, "weapon_min_damage", details.weaponMin);
		xml_add_text_node(response, "weapon_max_damage", details.weaponMax);
		xml_add_text_node(response, "gear_score", std::format("{:.0f}", hero.gearScore));
		xml_add_text_node(response, "stats", details.stats);
		xml_add_text_node(response, "stats_template", details.stats);
		// The numbers in the abilities' texts. The game knows them for the player's own heroes; no others are asked for yet.
		xml_add_text_node(response, "stats_template_ability", "0!0!0;");
		xml_add_text_node(response, "stats_template_ability_keyvalues", "0!0,0;");
		xml_add_text_node(response, "stats_ability_keyvalues", "0!0,0;");
		xml_add_text_node(response, "creature_parts", details.slots);

		constexpr std::array places { "ability_basic", "ability_special_1", "ability_special_2", "ability_random", "ability_passive" };
		for (size_t i = 0; i < places.size(); ++i) {
			xml_add_text_node(response, places[i], details.abilities[i].id);
		}
		for (const auto& ability : details.abilities) {
			auto node = response.append_child("ability");
			xml_add_text_node(node, "id", ability.id);
			xml_add_text_node(node, "locale_name", OrNone(ability.nameKey));
			xml_add_text_node(node, "locale_description", OrNone(ability.descriptionKey));
		}

		auto parts = response.append_child("parts");
		for (const auto& item : details.items) {
			WriteItem(parts, item);
		}
		xml_add_text_node(response, "png_large_url", hero.largePicture);
		xml_add_text_node(response, "png_thumb_url", hero.smallPicture);
	}

	std::string ProfilePage::TextKey(const std::string& heroName, const std::string& text) {
		const auto table = heroName.substr(0, heroName.rfind(' ')); // "Blitz Alpha"
		return std::format("{:#010x}!{}", utils::hash_id(table.c_str()), text);
	}
}
