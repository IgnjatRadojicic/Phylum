
// Include
#include "contacts.h"

#include "utils/functions.h"

#include <algorithm>
#include <utility>

// SporeNet
namespace SporeNet {
	namespace {
		constexpr std::pair<Contacts::List, const char*> names[] {
			{ Contacts::List::Friends, "friends" },
			{ Contacts::List::Ignored, "ignored" }
		};
	}

	const std::vector<Contact>& Contacts::Get(List list) const {
		static const std::vector<Contact> nobody;
		const auto found = mLists.find(list);
		return found != mLists.end() ? found->second : nobody;
	}

	bool Contacts::Has(List list, int64_t id) const {
		return std::ranges::contains(Get(list), id, &Contact::id);
	}

	bool Contacts::Add(List list, Contact contact) {
		if (Has(list, contact.id) || Get(list).size() >= mostOfAList) {
			return false;
		}
		mLists[list].push_back(std::move(contact));
		return true;
	}

	bool Contacts::Remove(List list, int64_t id) {
		const auto found = mLists.find(list);
		return found != mLists.end() && std::erase_if(found->second, [id](const Contact& contact) { return contact.id == id; }) > 0;
	}

	void Contacts::Read(const pugi::xml_node& node) {
		mLists.clear();
		for (const auto& [list, name] : names) {
			for (const auto& child : node.child("contacts").child(name).children("contact")) {
				Add(list, { utils::xml_get_text_node<int64_t>(child, "id"), utils::xml_get_text_node(child, "name"), utils::xml_get_text_node<uint32_t>(child, "since") });
			}
		}
	}

	void Contacts::Write(pugi::xml_node& node) const {
		auto contacts = node.append_child("contacts");
		for (const auto& [list, name] : names) {
			auto entries = contacts.append_child(name);
			for (const auto& contact : Get(list)) {
				auto entry = entries.append_child("contact");
				utils::xml_add_text_node(entry, "id", contact.id);
				utils::xml_add_text_node(entry, "name", contact.name);
				utils::xml_add_text_node(entry, "since", contact.since);
			}
		}
	}
}
