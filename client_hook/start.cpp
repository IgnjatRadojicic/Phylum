// Starts the game with our hook in it, waits until the game ends, and ends with the game's exit code.
//   PhylumStart.exe <path of Darkspore.exe>
// A Windows program of its own, because the launcher is a 64-bit program, and on Linux not a Windows one at all.
// The game gets this program's standard input and output, so that the hook can talk to the launcher.
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cwchar>
#include <string>

namespace {

int Fail(const char* what) {
	fprintf(stderr, "phylum failed: %s (error %lu)\n", what, GetLastError());
	return 120;
}

std::wstring FolderOf(const std::wstring& path) {
	const auto end = path.find_last_of(L"\\/");
	return end == std::wstring::npos ? L"." : path.substr(0, end);
}

// A second game notices the first and ends at once, which would look like one that was played and closed.
bool IsOpen(const std::wstring& exe) {
	const auto name = exe.substr(FolderOf(exe).size() + 1);
	const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (all == INVALID_HANDLE_VALUE) return false;
	PROCESSENTRY32W program{};
	program.dwSize = sizeof program;
	bool isOpen = false;
	for (BOOL more = Process32FirstW(all, &program); more && !isOpen; more = Process32NextW(all, &program))
		isOpen = _wcsicmp(program.szExeFile, name.c_str()) == 0;
	CloseHandle(all);
	return isOpen;
}

// The game is still at rest. A thread in it loads the hook; this program is 32-bit too, so the address is the same.
bool LoadInto(HANDLE game, const std::wstring& library) {
	const SIZE_T size = (library.size() + 1) * sizeof(wchar_t);
	void* text = VirtualAllocEx(game, nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (!text || !WriteProcessMemory(game, text, library.c_str(), size, nullptr)) return false;
	const auto load = reinterpret_cast<LPTHREAD_START_ROUTINE>(
		reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW")));
	const HANDLE thread = CreateRemoteThread(game, nullptr, 0, load, text, 0, nullptr);
	if (!thread) return false;
	DWORD loaded = 0;
	if (WaitForSingleObject(thread, 60'000) == WAIT_OBJECT_0) {
		GetExitCodeThread(thread, &loaded);
		VirtualFreeEx(game, text, 0, MEM_RELEASE);
	}
	CloseHandle(thread);
	return loaded != 0;
}

}  // namespace

int main() {
	int count = 0;
	wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
	if (!arguments || count != 2) {
		fputs("usage: PhylumStart.exe <path of Darkspore.exe>\n", stderr);
		return 121;
	}
	const std::wstring exe = arguments[1];
	if (IsOpen(exe)) {
		puts("phylum already-open");
		return 122;
	}
	wchar_t own[MAX_PATH * 4];
	const DWORD length = GetModuleFileNameW(nullptr, own, ARRAYSIZE(own));
	if (length == 0 || length == ARRAYSIZE(own)) return Fail("where am I");

	STARTUPINFOW startup{};
	startup.cb = sizeof startup;
	startup.dwFlags = STARTF_USESTDHANDLES;
	startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
	startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
	startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
	for (HANDLE handle : { startup.hStdInput, startup.hStdOutput, startup.hStdError })
		SetHandleInformation(handle, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);

	std::wstring command = L"\"" + exe + L"\"";
	PROCESS_INFORMATION game{};
	if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr,
			FolderOf(exe).c_str(), &startup, &game))
		return Fail("start the game");
	if (!LoadInto(game.hProcess, FolderOf(own) + L"\\PhylumHook.dll")) {
		const int code = Fail("load the hook");
		TerminateProcess(game.hProcess, 0);
		return code;
	}
	ResumeThread(game.hThread);
	CloseHandle(game.hThread);
	WaitForSingleObject(game.hProcess, INFINITE);
	DWORD code = 0;
	GetExitCodeProcess(game.hProcess, &code);
	return static_cast<int>(code);
}
