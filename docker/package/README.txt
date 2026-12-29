A Phylum server for a computer with Linux that is always on. Players join it by its address, and what they win stays on this server.

Run one of these on the computer that has Darkspore:

    Windows: double-click setup.cmd
    Linux:   ./setup.sh

It asks where the server should run. That can be a rented computer that you sign in to with SSH, or with Linux this one. Then it looks
for everything that is needed, asks you before it installs something, copies the game's data over and starts the server. The server
needs UDP port 42200.

For a new version, unpack the new package over this folder and run the same again. Your settings and all progress stay.

On the server, everything is in the folder "phylum-server". "data" and "panel-data" in there belong to your server, so make a copy of them
now and then. "game-data" comes from the game, so please do not give it to others.

The whole guide: https://github.com/IgnjatRadojicic/Phylum/blob/main/docs/hosting.md
