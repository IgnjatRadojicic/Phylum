#!/usr/bin/env bash
# pack-server.sh RECAP_SERVER [FOLDER]: packs phylum-server with the game server built before (darkspore_server/build/recap_server)
# into FOLDER/phylum-server.tar.gz. Needs the .NET SDK. How to use the pack: docs/hosting.md
set -euo pipefail
game_server=$(realpath "${1:?which recap_server?}")
out=$(realpath "${2:-.}")
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
dotnet publish src/Phylum.Server -c Release -r linux-x64 --self-contained -o "$work/phylum" -p:DebugType=none
install -D -m 755 "$game_server" "$work/phylum/server/recap_server"
cp src/Phylum.Server/phylum-server.service "$work/phylum/"
tar -C "$work" --owner=0 --group=0 --mode=go=rX,u+w -czf "$out/phylum-server.tar.gz" phylum
echo "$out/phylum-server.tar.gz"
