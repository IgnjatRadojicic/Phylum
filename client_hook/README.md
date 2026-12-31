# The helper that goes into the game

Two small programs for 32-bit Windows, as the game is. On Linux they run in the same Wine as the game.

- **`PhylumStart.exe`** starts `Darkspore.exe` with the hook in it, and ends when the game ends.
- **`PhylumHook.dll`** runs inside the game and does six things, in memory only. No file of the game is changed.
  - It leads the game's connections to our server on this computer, on the ports the launcher chose. A level's port too, if another program
    on this computer has it.
  - It lets the game accept our server's certificate, by a check the game itself can skip.
  - It signs the player in: when the game has reached the server, it asks the launcher for a one-time ticket and hands it to
    the game's own login. The form is not used, because it crashes the game when it is filled in before its opening film ends.
  - It mends the invite button of the game's Social window. As EA shipped it, the button never sent anything.
  - It keeps the game's own pages, such as the player's, from staying empty under Wine. Why is in `hook.cpp`, at `OurPrint`.
  - It shows the game more packages than its Data folder has, from a folder that the launcher names. That is how our new items get their
    names and effects.

If it does not know the game's program, it changes nothing and says so. The lines it exchanges with the launcher are in
`hook.cpp`, the ticket is in `docs/signin.md`.

Build it with `./build.sh` (needs MinGW, on Debian the package `g++-mingw-w64-i686-win32`).

It takes the place of ReCap's `RecapHooks.dll` and `RecapLauncher.exe` for the launcher, and shares no code with them.
