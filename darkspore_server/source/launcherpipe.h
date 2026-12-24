
#ifndef _LAUNCHERPIPE_HEADER
#define _LAUNCHERPIPE_HEADER

// Include
#include <functional>
#include <string>

// LauncherPipe
// The standard input the launcher holds open. Read past the C++ streams: one waiting in std::cin holds a lock that the
// end of the program may wait for.
class LauncherPipe {
	public:
		// Takes the input as it is now. On Windows opening a console may put another in its place.
		LauncherPipe();

		// Calls for each line, on a thread of its own, until the pipe closes.
		void Listen(std::function<void(std::string)> onLine) const;

	private:
#ifdef _WIN32
		void* mInput;
#else
		int mInput;
#endif
};

#endif
