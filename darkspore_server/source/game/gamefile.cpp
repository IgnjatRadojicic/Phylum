
// Include
#include "gamefile.h"

#include "utils/functions.h"

#include <charconv>
#include <algorithm>
#include <cctype>
#include <string>

// Game
namespace Game {
	namespace {
		bool SameName(const std::string& lhs, const std::string& rhs) {
			return std::ranges::equal(lhs, rhs, [](unsigned char a, unsigned char b) {
				return std::tolower(a) == std::tolower(b);
			});
		}
	}

	// GameFile
	std::filesystem::path GameFile::Find(const std::filesystem::path& path) {
		std::error_code error;
		if (path.empty() || std::filesystem::exists(path, error)) {
			return path;
		}

		const auto folder = path.has_parent_path() ? Find(path.parent_path()) : std::filesystem::path(".");
		if (folder.empty() || !path.has_filename()) {
			return {};
		}

		const auto name = path.filename().string();
		for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
			if (SameName(entry.path().filename().string(), name)) {
				return entry.path();
			}
		}
		return {};
	}

	uint32_t GameFile::GetAssetId(const std::string& name) {
		constexpr size_t hashLength = 10; // 0x and eight digits
		if (name.size() < hashLength || !name.starts_with("0x")) {
			return utils::hash_id(name);
		}

		uint32_t hash = 0;
		const auto* end = name.data() + hashLength;
		const auto [last, error] = std::from_chars(name.data() + 2, end, hash, 16);
		return error == std::errc() && last == end ? utils::hash_id(end, hash) : utils::hash_id(name);
	}
}
