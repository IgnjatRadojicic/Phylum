A Phylum server for a Linux computer that is always on. Players join it by its address, and what they win stays on this server.

You need Docker 28 or newer with its compose plugin, UDP port 42200, and your own copy of Darkspore.

To set it up, run this in here:

    ./setup.sh

It asks a few questions, downloads the programs and starts the server. If Darkspore is on another computer, open Phylum there, click
"Friends", "Your server" and "Prepare server files", and copy the file that it makes into this folder.

For a new version, unpack the new package over this folder and run ./setup.sh again. Your settings and all progress stay.

The folders "data" and "panel-data" hold everything that belongs to your server, so make a copy of them now and then. The folder
"game-data" comes from the game, so please do not give it to others.

The whole guide: https://github.com/IgnjatRadojicic/Phylum/blob/main/docs/hosting.md
