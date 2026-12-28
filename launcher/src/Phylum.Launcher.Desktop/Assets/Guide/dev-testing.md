# Why we test so much

Phylum copies a game that we did not write, and a change in one place can break an ability in another one. We cannot play all 24 planets after each change, so the computer checks as much as possible.

# Unit tests

A unit test calls one small part of the program and compares the result with what it should be. The server uses doctest for this. This is an example:

    #include <algorithm>
    #include <doctest/doctest.h>

    int Heal(int health, int most, int amount) {
        return std::min(health + amount, most);
    }

    TEST_CASE("healing stops at the maximum") {
        CHECK(Heal(90, 100, 25) == 100);
    }

The launcher uses xUnit, which looks similar in C#. You run its tests in each folder below launcher/tests:

    dotnet test

When we fix a mistake, we first write a test that shows it and watch it fail. Then we fix the code. A test that has never failed may not test what you think.

# Tests with real connections

The part for playing with friends is tested with two complete launchers on one computer, with real encryption between them. There are tests for a lost connection, a wrong key and a friend who sends nonsense.

Tests should not reach outside. An early version of ours nearly asked a real router to open a port, so now there is a pretend router that only exists in the tests.

A test that fails only sometimes is telling you something. One of ours got stuck about once in many runs. The reason was that two programs could share a UDP port on Linux, and the system gave the packets to either of them. We found it by repeating the test until it failed again.

# Playing it

Tests can say that the damage is calculated correctly, but not that a fight feels right. Our server has settings for trying things in the real game, for example enemies with more health or a level that starts at a place that you choose. They are described in BUILD.md, and the commands for development are in docs/devcommands.md.

We also learned to play what a new player plays. Before version 0.1.7, we had passed all 595 tests and played 1-1, but not the tutorial. There, the loading screen stood still at 0 percent.

# How a version is made

Finished versions are built by GitHub Actions. These are computers of GitHub that follow a list of steps in a text file, in our case .github/workflows/release.yml.

1. Two computers build the server, one with Linux and one with Windows.
2. Two more build the launcher and run its tests.
3. If all of this works, another one packs the installer and the AppImage.
4. The result becomes a draft, which only we can see. We try it with the real game and then publish it.

Because GitHub builds the files, you do not have to trust our own computers. GitHub also stores a proof of which code a file was built from. You can check a download with GitHub's program for the terminal:

    gh attestation verify PhylumLauncher-win-Setup.exe --repo IgnjatRadojicic/Phylum

## A build that failed

One of our builds stopped on Windows because a script used unzip, which was not installed there. It had always worked on our own computers. The script now uses a program that is part of Windows. This is a good reason to build on a clean computer, since it only has what you have written down.

[The documentation of GitHub Actions](https://docs.github.com/actions)
