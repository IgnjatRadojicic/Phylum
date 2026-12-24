
// Include
#include "launcherpipe.h"

#include <array>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <unistd.h>
#endif

namespace {
	// 0 once there is no more.
#ifdef _WIN32
	size_t ReadSome(void* input, std::array<char, 1024>& buffer) {
		DWORD count = 0;
		return ::ReadFile(input, buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr) ? count : 0;
	}
#else
	size_t ReadSome(int input, std::array<char, 1024>& buffer) {
		ssize_t count;
		do {
			count = ::read(input, buffer.data(), buffer.size());
		} while (count < 0 && errno == EINTR);
		return count > 0 ? static_cast<size_t>(count) : 0;
	}
#endif
}

#ifdef _WIN32
LauncherPipe::LauncherPipe() : mInput(::GetStdHandle(STD_INPUT_HANDLE)) {
#else
LauncherPipe::LauncherPipe() : mInput(STDIN_FILENO) {
#endif
	// Empty
}

void LauncherPipe::Listen(std::function<void(std::string)> onLine) const {
	std::thread([input = mInput, onLine = std::move(onLine)] {
		constexpr size_t longestLine = 4096;
		std::array<char, 1024> buffer;
		std::string line;
		while (const auto count = ReadSome(input, buffer)) {
			for (size_t i = 0; i < count; ++i) {
				if (buffer[i] == '\n') {
					onLine(std::exchange(line, {}));
				} else if (line.size() < longestLine) {
					line.push_back(buffer[i]);
				}
			}
		}
	}).detach();
}
