// Runs inside the game. Leads its connections to our server on this computer, signs the player in, and mends one button
// and the pages of the game's web engine.
// Nothing of the game's files is changed: all of this is in the running game's memory only.
//
// PHYLUM_PORTS in the environment tells which port to use in place of which, such as "80=8081,42127=42127". PHYLUM_PACKET_PORTS does the
// same for the levels, which are not connected to but sent packets: another program on this computer may have a level's port.
// PHYLUM_MORE_DATA names a folder with packages that the game shall find in its Data folder too, see ToOurs().
// The launcher is at the other end of the standard input and output. Lines to it:
//   phylum ready | phylum other-game | phylum more-data | phylum ticket?
// and the answer to the last one is "<account> <ticket>".
// The game writes there as well, in blocks that end in the middle of a line. So ours begin with a line end of their own.
#include <winsock2.h>
#include <windows.h>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>

namespace {

// The login screen of the Darkspore.exe that Steam has, version 5.3.0.103.
constexpr uintptr_t OnConnectedEntry = 0xfdf9a4;  // The screen's table of functions, the one for "the server is there"
constexpr uintptr_t OnConnected = 0x514530;
constexpr uintptr_t LoginPressed = 0x5148b0;      // What the form's button does. SignIn() below does the same
constexpr uintptr_t AnyCertificate = 0xe4771e;    // The jump taken when the game was told to accept any certificate
constexpr uintptr_t InviteByNumber = 0x447395;    // The invite button of the Social window: reads the name as a number
constexpr size_t LoginSent = 0x2a;                // In the screen: the button was pressed, take no second press

constexpr DWORD LauncherAnswers = 10'000;         // Milliseconds. After that the player gets the form
constexpr DWORD QuickRepeat = 20'000;             // A sign-in this soon after the last one means that one was refused

struct PortChange { u_short from, to; };
struct PortChanges {
	PortChange all[256];
	int count;
};
PortChanges connections, packets;

constexpr size_t LongestPath = 1024;
wchar_t gameData[LongestPath], moreData[LongestPath];  // Both whole and with "\\" at the end, or empty

// One look of the game through a folder: first at our packages there, then at its own.
struct Search {
	HANDLE ours, games;
	wchar_t wanted[LongestPath];
} searches[8];
SRWLOCK searching = SRWLOCK_INIT;

decltype(&gethostbyname) realGetHostByName;
decltype(&connect) realConnect;
decltype(&sendto) realSendTo;
decltype(&recvfrom) realRecvFrom;
decltype(&LoadLibraryW) realLoadLibrary;
decltype(&FindFirstFileW) realFindFirst;
decltype(&FindNextFileW) realFindNext;
decltype(&FindClose) realFindClose;
decltype(&CreateFileW) realCreateFile;

using PrintList = int(__cdecl*)(char*, const char*, va_list);
PrintList realPrintList;

void Tell(const char* line) {
	DWORD written;
	WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, static_cast<DWORD>(strlen(line)), &written, nullptr);
}

void ReadPorts(const char* name, PortChanges& changes) {
	static char text[4096];
	const DWORD length = GetEnvironmentVariableA(name, text, sizeof text);
	if (length == 0 || length >= sizeof text) return;
	for (char* at = text; *at && changes.count < static_cast<int>(sizeof changes.all / sizeof *changes.all);) {
		const auto from = strtoul(at, &at, 10);
		if (*at++ != '=') return;
		const auto to = strtoul(at, &at, 10);
		if (from == 0 || from > 65535 || to == 0 || to > 65535) return;
		changes.all[changes.count++] = { static_cast<u_short>(from), static_cast<u_short>(to) };
		if (*at == ',') ++at;
	}
}

// Every name the game asks for belonged to EA's servers, which are gone.
hostent* WSAAPI OurGetHostByName(const char*) {
	return realGetHostByName("127.0.0.1");
}

bool IsHere(const sockaddr* place, int length) {
	return place && place->sa_family == AF_INET && length >= static_cast<int>(sizeof(sockaddr_in))
		&& (ntohl(reinterpret_cast<const sockaddr_in*>(place)->sin_addr.s_addr) >> 24) == 127;
}

// Where it really goes, if it is one of ours.
bool Change(const PortChanges& changes, const sockaddr* to, int length, sockaddr_in& changed) {
	if (!IsHere(to, length)) return false;
	changed = *reinterpret_cast<const sockaddr_in*>(to);
	for (int k = 0; k < changes.count; ++k) {
		if (ntohs(changed.sin_port) != changes.all[k].from) continue;
		changed.sin_port = htons(changes.all[k].to);
		return true;
	}
	return false;
}

int WSAAPI OurConnect(SOCKET socket, const sockaddr* to, int length) {
	sockaddr_in changed;
	return Change(connections, to, length, changed) ? realConnect(socket, reinterpret_cast<const sockaddr*>(&changed), sizeof changed) : realConnect(socket, to, length);
}

int WSAAPI OurSendTo(SOCKET socket, const char* packet, int size, int flags, const sockaddr* to, int length) {
	sockaddr_in changed;
	return Change(packets, to, length, changed)
		? realSendTo(socket, packet, size, flags, reinterpret_cast<const sockaddr*>(&changed), sizeof changed) : realSendTo(socket, packet, size, flags, to, length);
}

// The game takes packets only from where it has sent its own, so the port has to look like that again.
int WSAAPI OurRecvFrom(SOCKET socket, char* packet, int size, int flags, sockaddr* from, int* length) {
	const int received = realRecvFrom(socket, packet, size, flags, from, length);
	if (received >= 0 && length && IsHere(from, *length)) {
		auto& port = reinterpret_cast<sockaddr_in*>(from)->sin_port;
		for (int k = 0; k < packets.count; ++k) {
			if (ntohs(port) != packets.all[k].to) continue;
			port = htons(packets.all[k].from);
			break;
		}
	}
	return received;
}

bool Replace(void* place, const void* value) {
	DWORD before;
	if (!VirtualProtect(place, sizeof value, PAGE_READWRITE, &before)) return false;
	memcpy(place, &value, sizeof value);
	return VirtualProtect(place, sizeof value, before, &before);
}

bool FillCode(uintptr_t address, uint8_t with, size_t size) {
	auto* code = reinterpret_cast<uint8_t*>(address);
	DWORD before;
	if (!VirtualProtect(code, size, PAGE_EXECUTE_READWRITE, &before)) return false;
	memset(code, with, size);
	FlushInstructionCache(GetCurrentProcess(), code, size);
	return VirtualProtect(code, size, before, &before);
}

// Our server cannot have EA's certificate, and the game knows no other. The connection stays on this computer.
bool AcceptOurCertificate() {
	return FillCode(AnyCertificate, 0xeb, 1);  // From "jump if" to "jump"
}

// EA shipped the button broken: it turns the player's name into a number, gets 0, and sends nothing, but says "You have
// invited". Without that step it sends the name, as /invite in the chat does. If this fails, only the button stays broken.
void MendInviteButton() {
	static const uint8_t toNumber[] = {
		0x6a, 0x0a, 0x6a, 0, 0x50, 0xe8, 0x41, 0x78, 0x69, 0, 0x8b, 0xc8, 0x83, 0xc4, 0x0c, 0x0b, 0xca, 0x0f, 0x84, 0x49, 0x0b, 0, 0
	};
	if (memcmp(reinterpret_cast<const void*>(InviteByNumber), toNumber, sizeof toNumber) == 0)
		FillCode(InviteByNumber, 0x90, sizeof toNumber);  // Instructions that do nothing
}

// Where a loaded program or library keeps the address of a function that it takes from another library. The function is given
// by its name, or as MAKEINTRESOURCE of its number.
void** ImportOf(HMODULE in, const char* library, const char* function) {
	auto* base = reinterpret_cast<uint8_t*>(in);
	auto* head = reinterpret_cast<IMAGE_NT_HEADERS32*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
	const auto imports = head->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
	if (!imports) return nullptr;
	for (auto* from = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + imports); from->Name; ++from) {
		if (_stricmp(reinterpret_cast<char*>(base + from->Name), library) != 0) continue;
		auto* names = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + from->OriginalFirstThunk);
		auto* functions = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + from->FirstThunk);
		for (; names->u1.AddressOfData; ++names, ++functions) {
			const bool byNumber = IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal);
			if (byNumber != !!IS_INTRESOURCE(function)) continue;
			if (byNumber ? MAKEINTRESOURCEA(IMAGE_ORDINAL32(names->u1.Ordinal)) == function
					: strcmp(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name, function) == 0)
				return reinterpret_cast<void**>(&functions->u1.Function);
		}
	}
	return nullptr;
}

template <typename Function>
bool ReplaceImport(HMODULE in, const char* library, const char* function, Function ours, Function& real) {
	void** place = ImportOf(in, library, function);
	if (!place) return false;
	real = reinterpret_cast<Function>(*place);
	return Replace(place, reinterpret_cast<const void*>(ours));
}

// The web engine copies the name of each function that a page calls with "%S", from a text without an end, and ends the copy
// itself afterwards. Windows' library stops at what it cannot convert, Wine's then copies nothing, so that the call gets lost
// and the page stays empty. Names are plain letters, so we stop at the first thing that is none.
int __cdecl OurPrint(char* into, const char* format, ...) {
	va_list values;
	va_start(values, format);
	int length = 0;
	if (strcmp(format, "%S") == 0) {
		constexpr int longest = 255;  // The engine has room for 256
		for (const auto* text = va_arg(values, const wchar_t*); length < longest && text[length] > 0 && text[length] < 0x7f; ++length)
			into[length] = static_cast<char>(text[length]);
		into[length] = '\0';
	} else {
		length = realPrintList(into, format, values);
	}
	va_end(values);
	return length;
}

void MendWebPages(HMODULE engine) {
	void** place = ImportOf(engine, "MSVCR90.dll", "sprintf");
	HMODULE library = nullptr;
	if (!place || *place == reinterpret_cast<void*>(&OurPrint)
		|| !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<const wchar_t*>(*place), &library))
		return;
	realPrintList = reinterpret_cast<PrintList>(reinterpret_cast<void*>(GetProcAddress(library, "vsprintf")));
	if (realPrintList) Replace(place, reinterpret_cast<const void*>(&OurPrint));
}

// The game loads its web engine for the first page, and gives it back while it ends. We must not hold on to it: one that
// stays longer is cleared away too late, and the game then ends with "R6025 pure virtual function call". So we only look
// on when the game loads it. If this fails, only its pages can stay empty.
HMODULE WINAPI OurLoadLibrary(const wchar_t* name) {
	const HMODULE loaded = realLoadLibrary(name);
	const wchar_t* file = name ? wcsrchr(name, L'\\') : nullptr;
	file = file ? file + 1 : name;
	const DWORD error = GetLastError();
	if (loaded && file && _wcsicmp(file, L"EAWebKit.dll") == 0) MendWebPages(loaded);
	SetLastError(error);
	return loaded;
}

// The game opens every package that it finds in Data and in Data\Locale\<language>, and of two with the same asset the first
// counts. So packages of the launcher's own can add to the game while its folder stays as it is: where the game looks for
// packages, it is shown those in the same place under PHYLUM_MORE_DATA before its own.
bool ToOurs(const wchar_t* wanted, wchar_t (&ours)[LongestPath]) {
	static const wchar_t ending[] = L".package";
	const size_t length = wanted ? wcslen(wanted) : 0, end = wcslen(ending), all = wcslen(gameData), more = wcslen(moreData);
	if (more == 0 || length < end || _wcsicmp(wanted + length - end, ending) != 0) return false;
	wchar_t whole[LongestPath];
	const DWORD size = GetFullPathNameW(wanted, LongestPath, whole, nullptr);
	if (size == 0 || size >= LongestPath || _wcsnicmp(whole, gameData, all) != 0 || size - all + more >= LongestPath) return false;
	wcscpy(ours, moreData);
	wcscpy(ours + more, whole + all);
	return true;
}

Search* SearchOf(HANDLE handle) {
	for (auto& search : searches)
		if (search.ours == handle) return &search;
	return nullptr;
}

HANDLE WINAPI OurFindFirst(const wchar_t* wanted, WIN32_FIND_DATAW* found) {
	wchar_t ours[LongestPath];
	if (wcslen(wanted) < LongestPath && ToOurs(wanted, ours)) {
		AcquireSRWLockExclusive(&searching);
		auto* search = SearchOf(nullptr);
		const HANDLE first = search ? realFindFirst(ours, found) : INVALID_HANDLE_VALUE;
		if (first != INVALID_HANDLE_VALUE) {
			search->ours = first;
			search->games = nullptr;
			wcscpy(search->wanted, wanted);
		}
		ReleaseSRWLockExclusive(&searching);
		if (first != INVALID_HANDLE_VALUE) return first;
	}
	return realFindFirst(wanted, found);
}

BOOL WINAPI OurFindNext(HANDLE handle, WIN32_FIND_DATAW* found) {
	AcquireSRWLockExclusive(&searching);
	BOOL more;
	if (auto* search = handle ? SearchOf(handle) : nullptr; !search) {
		more = realFindNext(handle, found);
	} else if (search->games) {
		more = search->games != INVALID_HANDLE_VALUE && realFindNext(search->games, found);
	} else if (more = realFindNext(handle, found); !more) {
		search->games = realFindFirst(search->wanted, found);
		more = search->games != INVALID_HANDLE_VALUE;
	}
	const DWORD error = GetLastError();
	ReleaseSRWLockExclusive(&searching);
	SetLastError(error);
	return more;
}

BOOL WINAPI OurFindClose(HANDLE handle) {
	AcquireSRWLockExclusive(&searching);
	if (auto* search = handle ? SearchOf(handle) : nullptr) {
		if (search->games && search->games != INVALID_HANDLE_VALUE) realFindClose(search->games);
		search->ours = search->games = nullptr;
	}
	ReleaseSRWLockExclusive(&searching);
	return realFindClose(handle);
}

HANDLE WINAPI OurCreateFile(const wchar_t* wanted, DWORD access, DWORD share, SECURITY_ATTRIBUTES* security, DWORD how, DWORD flags, HANDLE like) {
	wchar_t ours[LongestPath];
	if (access == GENERIC_READ && ToOurs(wanted, ours)) {
		const HANDLE file = realCreateFile(ours, access, share, security, OPEN_EXISTING, flags, like);
		if (file != INVALID_HANDLE_VALUE) {
			static LONG told;
			if (InterlockedExchange(&told, 1) == 0) Tell("\nphylum more-data\n");  // So the launcher knows that it works
			return file;
		}
	}
	return realCreateFile(wanted, access, share, security, how, flags, like);
}

// If this fails, the game runs with its own packages only.
void AddPackages(HMODULE game) {
	wchar_t folder[LongestPath], program[LongestPath];
	const DWORD given = GetEnvironmentVariableW(L"PHYLUM_MORE_DATA", folder, LongestPath);
	const DWORD length = GetModuleFileNameW(game, program, LongestPath);
	if (given == 0 || given >= LongestPath - 1 || length == 0 || length >= LongestPath) return;
	wchar_t* name = wcsrchr(program, L'\\');
	if (!name || name - program > static_cast<ptrdiff_t>(LongestPath) - 16) return;
	wcscpy(name, L"\\..\\Data\\");
	const DWORD size = GetFullPathNameW(program, LongestPath, gameData, nullptr);
	if (size == 0 || size >= LongestPath
		|| !ReplaceImport(game, "KERNEL32.dll", "FindClose", &OurFindClose, realFindClose)
		|| !ReplaceImport(game, "KERNEL32.dll", "FindNextFileW", &OurFindNext, realFindNext)
		|| !ReplaceImport(game, "KERNEL32.dll", "CreateFileW", &OurCreateFile, realCreateFile)
		|| !ReplaceImport(game, "KERNEL32.dll", "FindFirstFileW", &OurFindFirst, realFindFirst))
		return;
	wcscpy(moreData, folder);
	if (folder[given - 1] != L'\\') wcscat(moreData, L"\\");
}

struct Answer {
	char text[320];  // "<account>\0<ticket>": the server takes accounts of up to 200 characters
	const char* ticket;
};

DWORD WINAPI AskLauncher(void* into) {
	auto* answer = static_cast<Answer*>(into);
	Tell("\nphylum ticket?\n");
	const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
	size_t length = 0;
	for (char letter; length < sizeof answer->text - 1;) {
		DWORD read;
		if (!ReadFile(input, &letter, 1, &read, nullptr) || read == 0) return 0;
		if (letter == '\n') break;
		if (letter != '\r') answer->text[length++] = letter;
	}
	answer->text[length] = '\0';
	char* space = strchr(answer->text, ' ');
	if (!space || space == answer->text || !space[1]) return 0;
	*space = '\0';
	answer->ticket = space + 1;
	return 1;
}

// The answer is read on a thread of its own, so that a launcher that hangs does not hang the game.
bool GetTicket(Answer& result) {
	static Answer answer;
	static HANDLE asking;
	if (asking) {  // An earlier question was not answered in time. Two readers would share one line between them
		if (WaitForSingleObject(asking, 0) != WAIT_OBJECT_0) return false;
		CloseHandle(asking);
	}
	answer = {};
	asking = CreateThread(nullptr, 0, AskLauncher, &answer, 0, nullptr);
	DWORD good = 0;
	if (!asking || WaitForSingleObject(asking, LauncherAnswers) != WAIT_OBJECT_0) return false;
	GetExitCodeThread(asking, &good);
	if (!good) return false;
	result = answer;
	result.ticket = result.text + (answer.ticket - answer.text);
	SecureZeroMemory(&answer, sizeof answer);
	return true;
}

// Hands name and ticket to the game's own login, as its form does, but without the form: that one has its boxes only
// after its opening film, and a login before then crashes the game.
void SignIn(uint8_t* screen, void* login) {
	using MayLogIn = bool(__thiscall*)(void*);
	using LogIn = void(__thiscall*)(void*, const char*, const char*);
	if (!login || screen[LoginSent]) return;
	void** functions = *static_cast<void***>(login);
	if (!reinterpret_cast<MayLogIn>(functions[1])(login)) return;

	static DWORD last;
	const DWORD now = GetTickCount();
	if (last && now - last < QuickRepeat) return;  // Refused: the player sees the form and its message
	last = now | 1;

	Answer answer;
	if (!GetTicket(answer)) return;
	reinterpret_cast<LogIn>(functions[2])(login, answer.text, answer.ticket);  // It makes its own copies
	screen[LoginSent] = 1;
	SecureZeroMemory(&answer, sizeof answer);
}

// A member function of the game: it wants its object in ecx, and __fastcall gives us that one as the first value.
void __fastcall OurOnConnected(uint8_t* screen, void*, void* login) {
	reinterpret_cast<void(__thiscall*)(void*, void*)>(OnConnected)(screen, login);
	SignIn(screen, login);
}

bool IsTheKnownGame() {
	static const uint8_t onConnected[] = { 0x64, 0xa1, 0, 0, 0, 0, 0x6a, 0xff, 0x68, 0xff, 0x9f, 0xe9, 0 };
	static const uint8_t loginPressed[] = { 0x64, 0xa1, 0, 0, 0, 0, 0x6a, 0xff, 0x68, 0x52, 0xa0, 0xe9, 0 };
	static const uint8_t anyCertificate[] = { 0x80, 0xbf, 0x2c, 0x01, 0, 0, 0, 0x75, 0x48 };  // From 7 bytes before the jump
	const auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
	const auto* head = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
	return reinterpret_cast<uintptr_t>(base) == 0x400000
		&& head->OptionalHeader.SizeOfImage > OnConnectedEntry - 0x400000 + sizeof(uintptr_t)
		&& memcmp(reinterpret_cast<const void*>(OnConnected), onConnected, sizeof onConnected) == 0
		&& memcmp(reinterpret_cast<const void*>(LoginPressed), loginPressed, sizeof loginPressed) == 0
		&& memcmp(reinterpret_cast<const void*>(AnyCertificate - 7), anyCertificate, sizeof anyCertificate) == 0
		&& *reinterpret_cast<const uintptr_t*>(OnConnectedEntry) == OnConnected;
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, void*) {
	if (reason != DLL_PROCESS_ATTACH) return TRUE;
	DisableThreadLibraryCalls(self);
	if (!IsTheKnownGame()) {
		Tell("\nphylum other-game\n");
		return FALSE;
	}
	ReadPorts("PHYLUM_PORTS", connections);
	ReadPorts("PHYLUM_PACKET_PORTS", packets);
	const HMODULE game = GetModuleHandleW(nullptr);
	// The game names these functions by number only
	const bool ready = ReplaceImport(game, "WS2_32.dll", MAKEINTRESOURCEA(52), &OurGetHostByName, realGetHostByName)
		&& ReplaceImport(game, "WS2_32.dll", MAKEINTRESOURCEA(4), &OurConnect, realConnect)
		&& ReplaceImport(game, "WS2_32.dll", MAKEINTRESOURCEA(20), &OurSendTo, realSendTo)
		&& ReplaceImport(game, "WS2_32.dll", MAKEINTRESOURCEA(17), &OurRecvFrom, realRecvFrom)
		&& AcceptOurCertificate()
		&& Replace(reinterpret_cast<void*>(OnConnectedEntry), reinterpret_cast<const void*>(&OurOnConnected));
	MendInviteButton();
	ReplaceImport(game, "KERNEL32.dll", "LoadLibraryW", &OurLoadLibrary, realLoadLibrary);
	AddPackages(game);
	Tell(ready ? "\nphylum ready\n" : "\nphylum other-game\n");
	return ready;
}
