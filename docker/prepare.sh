#!/bin/sh
# Runs before the door, each time: the folders on the host's disk have to belong to the door's user. With the game at /game it also reads
# what the server needs out of it (docs/hosting.md). As the only container it starts as root, and has no network.
set -eu
for folder in /data /game-data; do
	chown -R 10001:10000 "$folder"
done
chmod 700 /data
for folder in /panel-data /panel-keys; do
	if [ -d "$folder" ]; then
		chown -R 10003:10000 "$folder"
		chmod 700 "$folder"
	fi
done
if [ -d /panel-web ]; then
	chown -R 10004:10000 /panel-web
	chmod 700 /panel-web
fi
chmod 750 /game-data  # The fleets read it as another user of the same group
if [ -n "$(ls -A /game 2>/dev/null)" ]; then
	# Unpacked in a folder of its own. The mounted one cannot be moved, and what is in it can
	exec setpriv --reuid=10001 --regid=10000 --clear-groups --no-new-privs env PHYLUM_DATA=/setup phylum-server setup /game
fi
if [ ! -d /game-data/serverdata ]; then
	echo "The folder game-data is empty. Read the game's data first: docs/hosting.md, \"Setting it up\"." >&2
	exit 1
fi
