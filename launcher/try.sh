#!/usr/bin/env bash
# Builds the launcher and opens it with everything it needs beside it, as an installed one has. Linux only, for trying it out.
# It keeps its own data and saves in .try/data, away from every other server on this computer.
#   try.sh PATH_OF_RECAP_SERVER
set -e
cd "$(dirname "$0")"
[ -x "$1" ] || { sed -n '2,4p' "$0"; exit 1; }
mkdir -p .try/programs/server .try/programs/game
cp -Lu "$1" .try/programs/server/recap_server
cp -ru ../darkspore_server/res/data .try/programs/server/
../client_hook/build.sh "$PWD/.try/programs/game"
./quic.sh
dotnet build src/Phylum.Launcher.Desktop -v q
PHYLUM_DATA="$PWD/.try/data" PHYLUM_PROGRAMS="$PWD/.try/programs" exec src/Phylum.Launcher.Desktop/bin/Debug/net10.0/Phylum
