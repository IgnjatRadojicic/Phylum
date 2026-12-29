# What you find here

These pages explain how Phylum is built and teach the tools behind it. You should have written some code before, in any language. You do not need experience with networks, Lua or C++, because each page starts from the beginning and then shows how we use the topic.

You can read the pages in any order, but if you want to work on the code, begin with "Building Phylum" and "The game and its server".

# The parts of Phylum

Phylum consists of three programs that work together, and the game itself is the fourth.

- The server is written in C++. It knows the accounts, runs the levels and decides every hit. It is in the folder darkspore_server.
- The launcher is written in C#. It prepares the game's data, keeps your profiles, starts everything and connects you with friends. It is in the folder launcher.
- The helper is a small DLL, also in C++. It runs inside the game and leads its connections to our server. It is in the folder client_hook.
- The game is your own copy of Darkspore. Its files stay as they are on your disk.

A public server has a few more programs, which are also written in C#, and a page for the browser in React. You find them beside the launcher in the folder launcher/src, and the page "Public servers" describes them.

When you press Play, the launcher starts the server and waits until it answers. Then it starts the game with the helper inside, and the helper asks the launcher for a ticket that signs you in. After that, the game talks to the server as it once talked to EA's.

## Why the server matters so much

In an online game, the program on your computer mostly shows things. It draws the enemy and plays the sound, but the server decides where the enemy stands and how much health it has left. When EA switched its servers off, that half of the game was gone, so we have to build it again.

Luckily EA left a lot behind. The scripts for abilities and effects are in the game's files, because the game uses them for its texts and animations. Our server runs these scripts, and we write the functions that they call.

# Where the code is

[Phylum on GitHub](https://github.com/IgnjatRadojicic/Phylum)

The folder docs explains single topics in depth, for example damage.md, loot.md or director.md, which is about how enemies appear. If you want to change a rule of the game, read the matching file there first. It says where each number comes from and which ones are only approximate.

# Rules for changes

- Use the game's own scripts and data where they have the answer. We only write a rule ourselves when the files do not contain it, and then we mark it as approximate.
- Never add files of the game to the repository, and nothing that was taken out of them either.
- Keep classes small, with one job each, and add tests for new logic.
- Write commit messages like this one, with the kind of change, the part and what is true now:

    fix(loot): a chest drops one item

If you are not sure whether an idea fits, open an issue first and ask.

[Issues](https://github.com/IgnjatRadojicic/Phylum/issues)
