
// Include
#include "herolist.h"

#include "utils/functions.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <pugixml.hpp>
#include <string_view>

// SporeNet
namespace SporeNet {
	namespace {
		constexpr std::array<std::string_view, 4> variants { "Alpha", "Beta", "Gamma", "Delta" };

		// "PC_EL_Mage_v2" is the third variant of "PC_EL_Mage".
		std::pair<std::string, size_t> SplitVariant(const std::string& id) {
			const auto mark = id.size() < 3 ? std::string::npos : id.size() - 3;
			if (mark != std::string::npos && id.compare(mark, 2, "_v") == 0 && id.back() > '0' && id.back() < '4') {
				return { id.substr(0, mark), static_cast<size_t>(id.back() - '0') };
			}
			return { id, 0 };
		}

		// A text is written "Blitz!0x0ababafd": the table, then the number in it, for one hero in capitals.
		std::string TextId(const std::string& key) {
			const auto split = key.find('!');
			auto id = split == std::string::npos ? std::string() : key.substr(split + 1);
			std::ranges::transform(id, id.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
			return id;
		}
	}

	std::vector<HeroKind> ReadHeroes(const std::filesystem::path& folder) {
		constexpr std::string_view ending = ".playerClass.xml";

		std::vector<HeroKind> heroes;
		std::error_code error;
		for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
			const auto file = entry.path().filename().string();
			if (!file.starts_with("PC_") || !file.ends_with(ending)) {
				continue;
			}
			const auto id = file.substr(0, file.size() - ending.size());
			const auto [base, variant] = SplitVariant(id);

			// The variants have texts of their own, but the game wants the first one's.
			pugi::xml_document own, first;
			if (!own.load_file(entry.path().c_str()) || !first.load_file((folder / (base + std::string(ending))).c_str())) {
				continue;
			}
			const auto node = own.child("playerclass");
			const auto name = utils::xml_get_text_node(node, "localeTableID");
			if (name.empty()) {
				continue;
			}
			heroes.push_back({
				.noun = utils::hash_id(id + ".Noun"),
				.name = name + " " + std::string(variants[variant]),
				.nameTextId = TextId(utils::xml_get_text_node(first.child("playerclass"), "nameLocaleKey")),
				.element = utils::xml_get_text_node<uint32_t>(node, "creatureType"),
				.heroClass = utils::xml_get_text_node<uint32_t>(node, "creatureClass")
			});
		}
		std::ranges::sort(heroes, {}, &HeroKind::name);
		return heroes;
	}
}
