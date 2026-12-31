# Signing in

`UserManager` knows who is signed in, `AuthComponent::SignIn` lets them in. The game sends an account name (`MAIL`) and a
password (`PASS`), and there are two ways in:

- **A password.** The one in the account's save. An empty one is refused, also when the save has none.
- **A ticket.** The launcher makes it, and our DLL hands it to the game's own login in place of the password. An
  account without a password can only be opened this way.

## The launcher's pipe

With `--launcher` the server reads its standard input (`LauncherPipe`, `ParseLauncherOrder`). Without it, never. Lines
are UTF-8 without a BOM and end in `\n` or `\r\n`. A line that is not exactly in one of these forms is dropped, and the log
does not repeat it.

    ticket <account> <ticket> <seconds> <player name>
    picture <account> <0-16>
    items <account> <0|1>
    release <account> <answer>
    mute <account> <seconds>
    change <account> <answer> <number> <what> <text>
    stop

- **ticket:** 32 lowercase hex characters, good for 1 to 600 seconds and one sign-in (`SignInTickets`). An account has one
  at most: a new one replaces it. A wrong try does not use it up. It is only ever in memory. The player's name is the rest of
  the line, and counts more than the one in the save: the player may have a new name since, or two friends the same one. If
  the account has no save yet, the sign-in makes one, as the registration does. A save that cannot be read is refused, not
  replaced.
- **items:** whether the player's game can show our new items ([variants.md](variants.md)). It goes with every ticket the account gets after it.
  Without it, no. It is only what their launcher says, so nothing but what they find and see depends on it.
- **picture:** the player's picture, `avatar_id` in the save. It goes with every ticket the account gets after it, and is set at
  the sign-in, also for a new account. Without it the save keeps the picture it has. The setup puts the pictures themselves
  into `data/www/static/avatar_png`, out of the player's own game.
- **release:** the player goes to another computer. They leave their level, are saved and forgotten, so that the next sign-in reads
  the file again. Then `storage/released/<answer>` appears; the answer is 32 lowercase hex characters. It does not appear if
  the progress could not be saved.
- **mute:** the player writes nothing in the chat for so long, 0 lets them again. It is only in memory, so the launcher says it again with
  the next ticket.
- **change:** the host gives the player something or takes it from them (`docs/hostchanges.md`).
- **stop:** ends the missions, saves everyone signed in, and ends the program. SIGTERM and Ctrl+C do the same.

If the pipe closes without `stop`, the server carries on, so that a running game is not cut off.

After a lost connection the game signs in again, and needs a new ticket.

## Where the server listens

Every port is opened on `SERVER_HOST` only, `127.0.0.1` unless `config.xml` says otherwise. RakNet, which runs the levels,
knows IPv4 addresses only.

Each level has a port of its own, the first free one of `SERVER_LEVEL_PORTS` (`LevelPorts`): as many levels can run at once as
there are ports. The game names a port when it asks for a level, always 3659, but the server decides and tells it. If none is
free, the game says that it is unable to start the planet and stays on the ship.

## Not tried

The pipe on Windows. The server takes it before it opens its console, which may put another input in its place.
