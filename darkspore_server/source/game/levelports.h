
#ifndef _GAME_LEVEL_PORTS_HEADER
#define _GAME_LEVEL_PORTS_HEADER

// Include
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string_view>
#include <vector>

// Game
namespace Game {
	// LevelPorts
	// The ports that levels may use, each by one level at a time. The game names a port when it asks for a level, always the
	// same, but the server decides: otherwise only one level could run, and a changed game could have any port opened.
	class LevelPorts {
		public:
			// One level's port. It is free again when this goes, so only let go of it once nothing listens there any more.
			class Lease {
				public:
					Lease(Lease&&) = default;
					Lease& operator=(Lease&&) = delete;
					~Lease();

					uint16_t Get() const { return mPort; }
					// Its place among the ports. 0 is the first.
					size_t GetIndex() const { return mIndex; }

				private:
					friend class LevelPorts;
					struct Taken;

					Lease(std::shared_ptr<Taken> taken, uint16_t port, size_t index);

					std::shared_ptr<Taken> mTaken; // Empty once it was moved from
					uint16_t mPort;
					size_t mIndex;
			};

			explicit LevelPorts(std::vector<uint16_t> ports);

			// The numbers in a text such as "3659,3661". Whatever is no port is left out, and so is one that is there twice.
			static std::vector<uint16_t> Parse(std::string_view text);

			// The first that is free, or nothing if all of them are in use. Those that cannot be opened are passed over.
			std::optional<Lease> Take(const std::function<bool(uint16_t)>& canOpen = nullptr);

		private:
			std::vector<uint16_t> mPorts;
			std::shared_ptr<Lease::Taken> mTaken;
	};
}

#endif
