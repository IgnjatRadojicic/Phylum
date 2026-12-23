
// Include
#include "gamefile.h"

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
}
