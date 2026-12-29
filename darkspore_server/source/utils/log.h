
#ifndef _UTILS_LOG_HEADER
#define _UTILS_LOG_HEADER

// Include
#include <iostream>
#include <string>
#include <string_view>
#include <format>

// utils
namespace utils {
	// extended
	class extended {
		public:
			constexpr extended(int32_t r, int32_t g, int32_t b);
			constexpr extended(int32_t idx);

			std::ostream& operator()(std::ostream& os) const;

		private:
			const int32_t mType;
			const int32_t mData[3];
	};

	std::ostream& timestamp(std::ostream& os);
	std::ostream& normal(std::ostream& os);

	std::ostream& bold(std::ostream& os);
	std::ostream& underline(std::ostream& os);
	std::ostream& nounderline(std::ostream& os);

	std::ostream& black(std::ostream& os);
	std::ostream& red(std::ostream& os);
	std::ostream& green(std::ostream& os);
	std::ostream& yellow(std::ostream& os);
	std::ostream& blue(std::ostream& os);
	std::ostream& magenta(std::ostream& os);
	std::ostream& cyan(std::ostream& os);
	std::ostream& white(std::ostream& os);

	// Extra
	std::ostream& operator<<(std::ostream& os, extended color);

	// What a player's game sent, for the log: in one line and not too long. Nobody may write lines of their own in there, or fill it.
	std::string OneLine(std::string_view text, size_t longest = 200);

	// Tells whoever hosts this server something they should know, such as that somebody's hero jumps about. The fleet reads this file. It is not
	// the log, where names and words of players are.
	void TellHost(std::string_view notice);

	// Startup
	void open_console();
};

#endif
