#!/usr/bin/env bash
# Builds PhylumHook.dll and PhylumStart.exe, both for 32-bit Windows as the game is: build.sh [folder for the result]
# Needs MinGW (Debian: g++-mingw-w64-i686-win32).
set -e
cd "$(dirname "$0")"
out="${1:-build}"
mkdir -p "$out"
flags="-std=c++20 -Os -s -static -Wall -Wextra -Werror -Wno-cast-function-type -Wl,--no-insert-timestamp"
i686-w64-mingw32-g++ $flags -shared hook.cpp -o "$out/PhylumHook.dll" -lws2_32
i686-w64-mingw32-g++ $flags -mwindows start.cpp -o "$out/PhylumStart.exe" -lshell32
