#!/usr/bin/env bash
# Sets up a Phylum server in this folder, or brings one up to date. It says what it does, and can be run again at any time.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"

PORT=42200 PACK=phylum-game-data.tar.gz GUIDE=https://github.com/IgnjatRadojicic/Phylum/blob/main/docs/hosting.md

say() { printf '%s\n' "$*"; }
stop() { printf '\n%s\n' "$*" >&2; exit 1; }

# ask VARIABLE "Question" "usual answer" REGULAR_EXPRESSION "what is wrong with the others"
ask() {
	local answer
	while true; do
		read -r -p "$2${3:+ [$3]}: " answer || stop "Nothing was changed."
		answer="${answer:-$3}"
		[[ "$answer" =~ ^($4)$ ]] && break  # In brackets: half of an "or" would do otherwise
		say "  $5"
	done
	printf -v "$1" '%s' "$answer"
}

check_computer() {
	[ "$(uname -s) $(uname -m)" = "Linux x86_64" ] || stop "This needs a 64-bit Linux on an Intel or AMD processor."
	command -v docker > /dev/null || stop "Docker is not installed. How to do that: https://docs.docker.com/engine/install/"
	DOCKER=(docker)
	if ! docker info > /dev/null 2>&1; then
		say "Your user may not use Docker, so this asks for your password (sudo)."
		sudo docker info > /dev/null 2>&1 || stop "Docker does not answer. Start it with: sudo systemctl enable --now docker"
		DOCKER=(sudo docker)
	fi
	local version
	version="$("${DOCKER[@]}" version --format '{{.Server.Version}}')"
	# In older ones, others in the same local network could reach the panel
	[ "${version%%.*}" -ge 28 ] 2> /dev/null || stop "This is Docker $version, and the server needs version 28 or newer: https://docs.docker.com/engine/install/"
	"${DOCKER[@]}" compose version > /dev/null 2>&1 || stop "Docker's compose plugin is missing: https://docs.docker.com/compose/install/linux/"
}

ask_for_settings() {
	say "Four questions. You can change all of it later."
	say
	local name address who entry=Whitelist fleets
	ask name "Name of the server, which players see" "Phylum Server" '[A-Za-z0-9_-][A-Za-z0-9 _-]{0,18}[A-Za-z0-9_-]|[A-Za-z0-9]' "Up to 20 letters, digits, spaces, - or _."
	say
	say "Players join with an address such as play.example.com, or with the server's internet address such as 203.0.113.7."
	ask address "Address (empty: the server finds out its internet address itself)" "" '([A-Za-z0-9]([A-Za-z0-9.-]{0,251}[A-Za-z0-9])?)?' "Only the name or the number, without http:// and without a port."
	say
	ask who "May everybody join who has the address? If not, you allow each player" "no" '[Yy]([Ee][Ss])?|[Nn][Oo]?' "yes or no"
	[[ "$who" =~ ^[Yy] ]] && entry=Public
	say
	say "A fleet is one game server for up to 16 players, and may take 1.5 GB of memory. This computer has $(awk '/^MemTotal/ { printf "%.1f GB", $2 / 1048576 }' /proc/meminfo)."
	ask fleets "How many fleets, 1 to 8" "1" '[1-8]' "A number from 1 to 8."
	mkdir -p data
	# The answers above can have no letter in them that means anything in JSON
	printf '{\n  "Name": "%s",\n%s  "Entry": "%s"\n}\n' "$name" "${address:+  \"Address\": \"$address\",
}" "$entry" > data/appsettings.json
	printf 'COMPOSE_PROFILES=fleets-%s\n' "$fleets" > .env  # The last one: from now on the questions are answered
}

# Parts of the game, which nobody but the host can give
have_game_data() { [ -d game-data ] && { [ -d game-data/serverdata ] || [ ! -r game-data ]; }; }  # Once it runs, the folder belongs to the server

take_game_data() {
	have_game_data && return
	if [ -f "$PACK" ]; then
		say "Unpacking $PACK"
		rm -rf game-data.unfinished && mkdir game-data.unfinished
		tar -xzf "$PACK" -C game-data.unfinished || stop "$PACK is damaged. Copy it here once more."
		[ -d game-data.unfinished/game-data/serverdata ] || stop "$PACK is not the file that Phylum makes."
		rm -rf game-data && mv game-data.unfinished/game-data game-data && rmdir game-data.unfinished
		return
	fi
	say
	say "The server needs parts of Darkspore, and they come from your own copy of the game."
	local game
	ask game "Folder of Darkspore on this computer (empty: it is on another one)" "" '.*' ""
	if [ -z "$game" ]; then
		say
		say "On the computer with the game, open Phylum, then \"Friends\", \"Your server\" and \"Prepare server files\"."
		say "Copy the file that it makes, $PACK, into this folder:"
		say "  $PWD"
		say "Then run ./setup.sh again. Your answers are kept."
		exit 0
	fi
	game="${game/#\~/$HOME}"
	[ -f "$game/Data/AssetData_Binary.package" ] || stop "There is no Darkspore in $game. It is the folder that has \"Data\" and \"DarksporeBin\" in it."
	say "Reading the game. That takes a minute or two."
	"${DOCKER[@]}" compose run --rm -v "$game:/game:ro" setup
}

get_ready() {
	say "Getting the server's programs"
	"${DOCKER[@]}" compose pull --quiet
}

start() {
	if [ -z "$("${DOCKER[@]}" compose ps --quiet door 2> /dev/null)" ] && command -v ss > /dev/null && [ -n "$(ss -Hlun "sport = :$PORT")" ]; then
		stop "Another program on this computer uses UDP port $PORT. Stop it first."
	fi
	"${DOCKER[@]}" compose up -d --remove-orphans
	say "Waiting until it is open"
	local again=0 door
	for _ in $(seq 60); do
		door="$("${DOCKER[@]}" compose ps --all --quiet door)"
		# Only what it has said since it started: the line of its last start is there as well. No "grep -q", which would hang up on Docker
		"${DOCKER[@]}" logs --since "$("${DOCKER[@]}" inspect --format '{{.State.StartedAt}}' "$door")" "$door" 2>&1 | grep "Open on UDP port" > /dev/null && return
		# One that ends is started again and again, and will not get any better by waiting
		[ "$("${DOCKER[@]}" inspect --format '{{.State.Status}}' "$door")" = running ] || again=$((again + 1))
		[ "$again" -ge 8 ] && break
		sleep 2
	done
	"${DOCKER[@]}" compose logs --tail 20 door
	stop "The server does not open. Above is what it said last. The guide: $GUIDE"
}

tell() {
	local address code
	address="$("${DOCKER[@]}" compose exec -T door phylum-server address 2> /dev/null || true)"
	code="$("${DOCKER[@]}" compose logs panel 2> /dev/null | sed -n 's/.*with this code: \([^ ]*\).*/\1/p' | tail -1)"
	say
	say "Your server is open."
	say
	say "  Players join with:  ${address:-(see the guide)}"
	say "  Open for them:      UDP port $PORT, in the firewall of your provider or in your router"
	say "  The panel:          http://localhost:42280 in the browser of this computer"
	if [ -n "${SSH_CONNECTION:-}" ]; then
		say "                      From your own computer, first run this there and leave it open:"
		say "                      ssh -L 42280:localhost:42280 $USER@$(awk '{ print $3 }' <<< "$SSH_CONNECTION")"
	fi
	[ -n "$code" ] && say "  Your first visit:   the panel asks for this code: $code"
	say
	say "Everything else is in the guide: $GUIDE"
}

check_computer
if [ -f .env ]; then
	if [ -n "$("${DOCKER[@]}" compose ps --all --quiet door 2> /dev/null)" ]; then
		say "There is a server in this folder already. Its settings and all progress stay as they are."
		ask go "Bring it up to this version? Everybody is sent home first, with their progress" "yes" '[Yy]([Ee][Ss])?|[Nn][Oo]?' "yes or no"
		[[ "$go" =~ ^[Yy] ]] || { say "Nothing was changed."; exit 0; }
	fi
else
	ask_for_settings
fi
get_ready
take_game_data
start
tell
