
// Include
#include "profilepage.h"

#include "utils/functions.h"

#include <format>

// SporeNet
namespace SporeNet {
	namespace {
		void WriteHero(pugi::xml_node& creatures, const ProfileHero& hero) {
			using utils::xml_add_text_node;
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

	std::string ProfilePage::TextKey(const std::string& heroName, const std::string& text) {
		const auto table = heroName.substr(0, heroName.rfind(' ')); // "Blitz Alpha"
		return std::format("{:#010x}!{}", utils::hash_id(table.c_str()), text);
	}
}
