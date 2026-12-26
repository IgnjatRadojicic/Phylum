
#ifndef _GAME_DEV_COMMAND_LINE_HEADER
#define _GAME_DEV_COMMAND_LINE_HEADER

// Include
#include <glm/glm.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Game
namespace Game {
	// A development command as it was typed: "tp 10 20 0" is the command tp with three arguments. "as friend tp 10 20 0" is the
	// same for the hero of the player called friend.
	class DevCommandLine {
		public:
			explicit DevCommandLine(std::string_view text);

			const std::string& GetName() const;
			// Whose hero it is for. Empty when it does not say.
			const std::string& GetPlayer() const;
			// Empty when there are fewer arguments.
			std::string_view GetArgument(size_t index) const;
			std::optional<float> GetNumber(size_t index) const;
			// The first three arguments, when all are numbers.
			std::optional<glm::vec3> GetPosition() const;
			// "on" or "off"; without either it flips the current value.
			bool GetSwitch(bool current) const;

		private:
			std::string mName;
			std::string mPlayer;
			std::vector<std::string> mArguments;
	};

	// Whether commands are taken from there. Not from a friend who plays on this computer's server: their launcher's
	// connection ends here, as 127.0.0.2 or above, while the player's own game is 127.0.0.1.
	bool MayGiveDevCommands(std::string_view address);
}

#endif
