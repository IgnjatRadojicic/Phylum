#!/usr/bin/env bash
# setup.sh [USER@SERVER]: sets up a Phylum server, on this computer or on another one that you can reach with SSH. It looks for what is needed,
# asks before it installs something, copies the game's data over and starts everything. Run it again for a new version.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"

PORT=42200 PACK=phylum-game-data.tar.gz REPO=https://github.com/IgnjatRadojicic/Phylum GAME_IN_STEAM=102830
GUIDE=$REPO/blob/main/docs/hosting.md LAUNCHER=PhylumLauncher.AppImage

say() { printf '%s\n' "$*"; }
found() { printf '  %-10s %s\n' "$1" "$2"; }
stop() { printf '\n%s\n' "$*" >&2; exit 1; }

# ask VARIABLE "Question" "usual answer" REGULAR_EXPRESSION "what is wrong with the others"
ask() {
	local answer
	while true; do
		read -r -p "$2${3:+ [$3]}: " answer || stop "Nothing more was changed."
		answer="${answer:-$3}"
		[[ "$answer" =~ ^($4)$ ]] && break  # In brackets: half of an "or" would do otherwise
		say "  $5"
	done
	printf -v "$1" '%s' "$answer"
}

# wants "Question" "yes or no, the usual answer"
wants() { local decision; ask decision "$1" "$2" '[Yy]([Ee][Ss])?|[Nn][Oo]?' "yes or no"; [[ "$decision" =~ ^[Yy] ]]; }

# --- What the computer with the server needs

check_docker() {
	[ "$(uname -s) $(uname -m)" = "Linux x86_64" ] || stop "The server needs a 64-bit Linux on an Intel or AMD processor."
	if ! command -v docker > /dev/null; then
		found Docker "is not installed"
		wants "  Install it now, with Docker's own script from https://get.docker.com? It needs your password" "yes" || stop "Without Docker there is no server. How to install it: https://docs.docker.com/engine/install/"
		command -v curl > /dev/null || stop "This needs \"curl\". Install it, such as with: sudo apt install curl"
		curl -fsSL https://get.docker.com -o get-docker.sh && sudo sh get-docker.sh || stop "That did not work. How to do it by hand: https://docs.docker.com/engine/install/"
		rm -f get-docker.sh
	fi
	DOCKER=(docker)
	if ! docker info > /dev/null 2>&1; then
		say "  Your user may not use Docker, or it does not run, so this may ask for your password."
		DOCKER=(sudo docker)
		if ! sudo docker info > /dev/null 2>&1; then
			sudo systemctl enable --now docker > /dev/null 2>&1 || true
			sudo docker info > /dev/null 2>&1 || stop "Docker does not answer. Look at: systemctl status docker"
		fi
	fi
	local version
	version="$("${DOCKER[@]}" version --format '{{.Server.Version}}')"
	# In older ones, others in the same local network could reach the panel
	[ "${version%%.*}" -ge 28 ] 2> /dev/null || stop "This is Docker $version, and the server needs version 28 or newer: https://docs.docker.com/engine/install/"
	"${DOCKER[@]}" compose version > /dev/null 2>&1 || stop "Docker's compose plugin is missing: https://docs.docker.com/compose/install/linux/"
	found Docker "$version"
}

check_room() {
	local free
	free="$(df -Pk . | awk 'NR == 2 { print int($4 / 1048576) }')"
	[ "$free" -ge 3 ] || stop "There are only $free GB free on this disk. The server needs 3 GB, and more with the time."
	found Disk "$free GB free"
	if [ -z "$("${DOCKER[@]}" compose ps --quiet door 2> /dev/null)" ] && command -v ss > /dev/null && [ -n "$(ss -Hlun "sport = :$PORT")" ]; then
		stop "Another program on this computer uses UDP port $PORT. Stop it first."
	fi
	found Port "$PORT is free"
}

# --- Darkspore, which nobody but the host can give

libraries() {
	local home list
	for home in "$HOME/.local/share/Steam" "$HOME/.steam/steam" "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam" "$HOME/snap/steam/common/.local/share/Steam"; do
		list="$home/steamapps/libraryfolders.vdf"
		[ -f "$list" ] && { echo "$home"; sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)".*/\1/p' "$list"; }
	done
	return 0
}

is_game() { [ -f "$1/Data/AssetData_Binary.package" ] && [ -f "$1/Data/PreBaked.package" ] && [ -f "$1/DarksporeBin/Darkspore.exe" ]; }

# Sets GAME, or leaves it empty. One that Steam is still downloading does not count: its files are there before they are complete
find_game() {
	local library note state
	GAME=
	while read -r library; do
		is_game "$library/steamapps/common/Darkspore" || continue
		for note in "$library"/steamapps/appmanifest_{99890,102830}.acf; do
			[ -f "$note" ] && state="$(sed -n 's/.*"StateFlags"[[:space:]]*"\([0-9][0-9]*\)".*/\1/p' "$note" | head -1)" && [ $((${state:-4} & 4)) = 0 ] && continue 2
		done
		GAME="$library/steamapps/common/Darkspore"
		return
	done < <(libraries)
}

# From Steam if there is a desktop, or from a folder that the host names. Leaves GAME empty if it is on another computer
get_game() {
	find_game
	if [ -z "$GAME" ]; then
		found Darkspore "is not installed here"
		if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ] && command -v steam > /dev/null \
			&& wants "  Get it from Steam now? The demo is free and has the whole game, about 6 GB" "yes"; then
			xdg-open "steam://install/$GAME_IN_STEAM" > /dev/null 2>&1 || steam "steam://install/$GAME_IN_STEAM" > /dev/null 2>&1 &
			say "  Click \"Install\" in Steam. This goes on by itself once it is there. Ctrl+C ends it, and you can start it again later."
			while find_game; [ -z "$GAME" ]; do sleep 5; done
		else
			ask GAME "  Its folder, if it is here all the same (empty: it is on another computer)" "" '.*' ""
			GAME="${GAME/#\~/$HOME}"
			[ -z "$GAME" ] && return
			is_game "$GAME" || stop "There is no Darkspore in $GAME. It is the folder that has \"Data\" and \"DarksporeBin\" in it."
		fi
	fi
	found Darkspore "$GAME"
}

have_game_data() { [ -d game-data ] && { [ -d game-data/serverdata ] || [ ! -r game-data ]; }; }  # Once it runs, the folder belongs to the server

# --- The server on this computer

ask_for_settings() {
	say
	say "Four questions. You can change all of it later."
	say
	local name address entry=Whitelist fleets
	ask name "Name of the server, which players see" "Phylum Server" '[A-Za-z0-9_-][A-Za-z0-9 _-]{0,18}[A-Za-z0-9_-]|[A-Za-z0-9]' "Up to 20 letters, digits, spaces, - or _."
	say
	say "Players join with an address such as play.example.com, or with the server's internet address such as 203.0.113.7."
	ask address "Address (empty: the server finds out its internet address itself)" "" '([A-Za-z0-9]([A-Za-z0-9.-]{0,251}[A-Za-z0-9])?)?' "Only the name or the number, without http:// and without a port."
	say
	if wants "May everybody join who has the address? If not, you allow each player" "no"; then entry=Public; fi
	say
	say "A fleet is one game server for up to 16 players, and may take 1.5 GB of memory. This computer has $(awk '/^MemTotal/ { printf "%.1f GB", $2 / 1048576 }' /proc/meminfo)."
	ask fleets "How many fleets, 1 to 8" "1" '[1-8]' "A number from 1 to 8."
	mkdir -p data
	# The answers above can have no letter in them that means anything in JSON
	printf '{\n  "Name": "%s",\n%s  "Entry": "%s"\n}\n' "$name" "${address:+  \"Address\": \"$address\",
}" "$entry" > data/appsettings.json
	printf 'COMPOSE_PROFILES=fleets-%s\n' "$fleets" > .env  # The last one: from now on the questions are answered
}

take_game_data() {
	have_game_data && return
	if [ -n "${GAME:-}" ]; then
		say "Reading the game"
		"${DOCKER[@]}" compose run --rm -v "$GAME:/game:ro" setup
		return
	fi
	say "Unpacking the game's data"
	rm -rf game-data.unfinished && mkdir game-data.unfinished
	tar -xzf "$PACK" -C game-data.unfinished || stop "$PACK is damaged. Copy it here once more."
	[ -d game-data.unfinished/game-data/serverdata ] || stop "$PACK is not the file that Phylum makes."
	rm -rf game-data && mv game-data.unfinished/game-data game-data && rmdir game-data.unfinished
}

start() {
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

set_up_here() {
	say "Looking for what the server needs"
	check_docker
	check_room
	if have_game_data; then
		found "Game data" "is there"
	elif [ -f "$PACK" ]; then
		found "Game data" "$PACK"
	else
		get_game
		if [ -z "$GAME" ]; then
			stop "The server needs parts of Darkspore. Run this on the computer that has the game instead, with Linux as ./setup.sh YOU@THIS_SERVER, or with
Windows as setup.cmd. It copies all that is needed to this one."
		fi
	fi
	if [ ! -f .env ]; then
		ask_for_settings
	elif [ -n "$("${DOCKER[@]}" compose ps --all --quiet door 2> /dev/null)" ]; then
		say
		say "There is a server in this folder already. Its settings and all progress stay as they are."
		wants "Bring it up to this version? Everybody is sent home first, with their progress" "yes" || { say "Nothing was changed."; exit 0; }
	fi
	say
	say "Getting the server's programs"
	"${DOCKER[@]}" compose pull --quiet
	take_game_data
	start
	tell
}

# --- The server on another computer, and the game on this one

# The launcher knows how to read the game. Sets PHYLUM
get_launcher() {
	local place
	PHYLUM="${PHYLUM:-}"
	[ -n "$PHYLUM" ] && return
	for place in "$PWD/$LAUNCHER" "$HOME"/{Applications,Downloads,Desktop,.local/bin}/PhylumLauncher*.AppImage; do
		[ -f "$place" ] && { PHYLUM="$place"; break; }
	done
	if [ -z "$PHYLUM" ]; then
		found Phylum "was not found here"
		wants "  Download it now? 60 MB. It reads what the server needs out of the game" "yes" || stop "Nothing was changed."
		curl -fL --progress-bar "$REPO/releases/download/v$(cat VERSION)/$LAUNCHER" -o "$LAUNCHER.unfinished" || stop "That did not work: $REPO/releases"
		mv "$LAUNCHER.unfinished" "$LAUNCHER"
		PHYLUM="$PWD/$LAUNCHER"
	fi
	chmod +x "$PHYLUM"
	found Phylum "$PHYLUM"
}

pack_game_data() {
	say "Reading what the server needs out of the game"
	local end=0
	"$PHYLUM" --server-files "$PWD/$PACK" 2> phylum.log || end=$?
	case "$end" in
		0) rm -f phylum.log ;;
		2) stop "Phylum does not find Darkspore. Open Phylum once, show it the folder there, and close it again." ;;
		3) stop "One of Darkspore's files is damaged. In Steam: right-click it, \"Properties\", \"Installed Files\", \"Verify integrity of game files\"." ;;
		4) stop "The file could not be written. Is the disk full?" ;;
		5) stop "Phylum is open. Close it, and run this again." ;;
		*) stop "Phylum could not do it. It says why in $PWD/phylum.log. If it opened a window, it is too old for this: get the newest one from $REPO/releases" ;;
	esac
}

set_up_there() {
	local server="$1" lines there=no
	say "Looking for what this computer needs"
	command -v ssh > /dev/null && command -v scp > /dev/null || stop "\"ssh\" is missing here. Install it, such as with: sudo apt install openssh-client"
	found SSH "is there"
	say
	say "Signing in to $server. The first time, SSH asks whether you trust this computer: answer \"yes\". The password goes to SSH alone."
	lines="$(mktemp -d)"
	# One line for all that follows, so that the password is asked for once
	local ssh=(-o ControlMaster=auto -o "ControlPath=$lines/line" -o ControlPersist=300)
	# shellcheck disable=SC2064  # They are to be read now
	trap "ssh -o ControlPath='$lines/line' -O exit '$server' > /dev/null 2>&1 || true; rm -rf '$lines'" EXIT
	there="$(ssh "${ssh[@]}" "$server" 'mkdir -p phylum-server && { [ -d phylum-server/game-data ] || [ -f phylum-server/'"$PACK"' ]; } && echo yes || echo no')" || stop "That did not work. Can you sign in with this? ssh $server"
	if [ "$there" = no ] && [ ! -f "$PACK" ]; then
		say
		say "Looking for the game"
		get_game
		[ -n "$GAME" ] || stop "Run this on the computer that has Darkspore."
		get_launcher
		pack_game_data
	fi
	say "Copying to $server"
	scp -q "${ssh[@]}" setup.sh compose.yaml Caddyfile README.txt LICENSE LICENSES.md VERSION "$server:phylum-server/" || stop "The line broke. Run this again."
	if [ "$there" = no ]; then
		# Under another name until it is whole: a line that breaks must not leave half of it as the right one
		scp "${ssh[@]}" "$PACK" "$server:phylum-server/$PACK.part" && ssh "${ssh[@]}" "$server" "mv phylum-server/$PACK.part phylum-server/$PACK" || stop "The line broke. Run this again."
	fi
	say "From here on, this is $server"
	say
	ssh -t "${ssh[@]}" "$server" 'cd phylum-server && ./setup.sh --here'
}

case "${1:-}" in
	--here) set_up_here ;;
	-*) sed -n '2,3s/^# //p' "$0" ;;
	?*) set_up_there "$1" ;;
	"")
		if [ ! -f .env ] && [ ! -f "$PACK" ] && [ ! -d game-data ] && [ -z "${SSH_CONNECTION:-}" ]; then
			say "Where should the server run?"
			ask where "On this computer (empty), or on another one that you sign in to, such as root@203.0.113.7" "" '([A-Za-z0-9._-]+@)?[A-Za-z0-9][A-Za-z0-9.:-]*|' "Like this: NAME@ADDRESS"
			say
			[ -n "$where" ] && { set_up_there "$where"; exit; }
		fi
		set_up_here ;;
esac
