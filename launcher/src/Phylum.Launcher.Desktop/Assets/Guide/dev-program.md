# Why we look into the program

Some answers are not in the scripts or data files. How long is a certain message, and what does its third number mean? The game has to know this to read it, so the answer is in Darkspore.exe.

The program was written in C++ and compiled to machine code. The names of variables and the comments are gone, but the logic is still there. Working it out is called reverse engineering.

# Ghidra

Ghidra is a free tool that translates machine code back into something like C. It cannot know the original names, so you get code like this. We made up the example:

    int FUN_00401a30(int param_1) {
        if (*(float *)(param_1 + 0x40) <= 0.0) {
            return 0;
        }
        return 1;
    }

You see that a decimal number is read 0x40 bytes after the start of some object, and the answer is 0 if it is not above zero. It could be a function that asks whether a creature is alive, and the place 0x40 could be its health. You write that down as an idea and check it at other places that use the same number.

## Where to begin

A program like this has many thousands of functions, so you do not read it from the beginning. Look for something that you know:

- A text that you see in the game. Ghidra shows where the program uses it.
- A rare number, such as the hash of a name.
- The name of a script function. The program has to register it with Lua, and beside the name is the address of the function.

From there, you go to the functions that call it, or to those that it calls.

## A matching number proves little

We once looked for the values 1, 1.4, 1.8 and 2.2, because enemies get stronger with more players. The same numbers were at several places in the program that had nothing to do with it. We were only sure when we had found the code that counts the players and picks one of the four values.

# Addresses in our code

You will find comments such as "client 0x9ffa30" in the server. This is the address of the function in Darkspore.exe where we have read the rule. They are for version 5.3.0.103, the one that Steam has. With Ghidra you can go there and check whether we understood it correctly.

# The helper inside the game

The helper, PhylumHook.dll, is a library that runs inside the game's process. PhylumStart.exe starts the game and loads it.

A program on Windows does not contain functions such as "connect" itself. It has a table with the addresses of the functions that it takes from Windows. If you write another address into that table, the program calls your function without noticing. This is called a hook. Ours looks at the port that the game wants to connect to, replaces it if necessary and then calls the real function.

The helper does five things, and client_hook/README.md lists them. One of them repairs a mistake of EA. The invite button in the Social window read the name of your friend as a number, so it never sent anything.

Before it changes anything, the helper checks that it knows this version of the game. If not, it leaves everything as it is and tells the launcher. All changes are made in memory and are gone when you close the game.

The game is a 32-bit program, so the helper has to be one as well. We build it with MinGW, a compiler that makes Windows programs on Linux.

[Ghidra on GitHub](https://github.com/NationalSecurityAgency/ghidra)
