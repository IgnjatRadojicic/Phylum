#!/usr/bin/env bash
# Makes the files of a release: the installer for Windows or the AppImage for Linux, and what the launcher updates itself from.
#   pack.sh linux|win VERSION SERVER_PROGRAM FOLDER_OF_THE_HOOK OUTPUT_FOLDER
# With earlier releases in the output folder, it also makes the small update from the last one.
set -e
[ $# = 5 ] || { sed -n '2,4p' "$0"; exit 1; }
system="$1" version="$2" server="$(realpath "$3")" hook="$(realpath "$4")" output="$(realpath -m "$5")"
cd "$(dirname "$0")"
case "$system" in
  linux) program=Phylum server_name=recap_server icon=src/Phylum.Launcher.Desktop/Assets/phylum-logo.png ;;
  # The server needs Microsoft's C++ runtime. The installer gets it from Microsoft if it is missing
  win) program=Phylum.exe server_name=recap_server.exe icon=src/Phylum.Launcher.Desktop/Assets/phylum.ico needs=(--framework vcredist143-x64) ;;
  *) echo "Unknown system: $system" >&2; exit 1 ;;
esac
files="$(mktemp -d)"
trap 'rm -rf "$files"' EXIT

./quic.sh
dotnet publish src/Phylum.Launcher.Desktop -c Release -r "$system-x64" --self-contained -p:Version="$version" -p:DebugType=none -o "$files" -v q
mkdir -p "$files/server" "$files/game"
cp "$server" "$files/server/$server_name"
cp -r ../darkspore_server/res/data "$files/server/data"
# The pages for registering and for the old launcher show art of the game, and nobody needs them here: the launcher signs in
pages="$files/server/data/www/static"
rm -r "$pages/assets" "$pages/bootstrap" "$pages/web/sporelabsgame/register"
cp "$hook/PhylumStart.exe" "$hook/PhylumHook.dll" "$files/game/"

# Never name the package "Phylum": on Windows it is installed in %LocalAppData%\NAME, and uninstalling deletes that folder.
# The launcher keeps the players' progress in %LocalAppData%\Phylum
dotnet tool restore > /dev/null
dotnet vpk "[$system]" pack --packId PhylumLauncher --packTitle Phylum --packAuthors Phylum --packVersion "$version" \
  --packDir "$files" --mainExe "$program" --icon "$icon" --outputDir "$output" "${needs[@]}"
