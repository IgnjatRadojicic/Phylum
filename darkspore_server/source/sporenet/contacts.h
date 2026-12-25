
#ifndef _SPORENET_CONTACTS_HEADER
#define _SPORENET_CONTACTS_HEADER

// Include
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <pugixml.hpp>

// SporeNet
namespace SporeNet {
	// Contact
	struct Contact {
		int64_t id = 0;
		std::string name; // As it was when they were added, since they need not be signed in
		uint32_t since = 0;
	};

	// Contacts
	// Whom a player has as a friend, and whom they do not want to hear from. The numbers are the game's own.
	class Contacts {
		public:
			enum class List : uint32_t { Ignored = 4, Friends = 5 };
			static constexpr size_t mostOfAList = 100;

			const std::vector<Contact>& Get(List list) const;
			bool Has(List list, int64_t id) const;
			// False for one who is there already, or when the list is full.
			bool Add(List list, Contact contact);
			bool Remove(List list, int64_t id);

			void Read(const pugi::xml_node& node);
			void Write(pugi::xml_node& node) const;

		private:
			std::map<List, std::vector<Contact>> mLists;
	};
}

#endif
