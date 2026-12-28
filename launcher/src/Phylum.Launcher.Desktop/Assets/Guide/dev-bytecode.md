# What bytecode is

A computer does not understand Lua. Before a script runs, Lua translates it into simple steps, such as "load a number" or "subtract these two". These steps are called bytecode, and the part of Lua that executes them is the virtual machine.

You can store the bytecode in a file and ship it without the source. EA did this with Darkspore, so we have the steps of each script, but the text that a programmer once typed is gone, with its comments.

# Looking at it

The tool luac comes with Lua, on Debian and Ubuntu as luac5.1 in the package lua5.1. Take this script:

    local damage = 10
    function Hit(target)
        target.health = target.health - damage
    end

These two commands compile it and list the steps:

    luac5.1 -o hit.luac hit.lua
    luac5.1 -l hit.luac

For the function Hit, the list looks like this:

    1  [3]  GETTABLE  1 0 -1  ; "health"
    2  [3]  GETUPVAL  2 0     ; damage
    3  [3]  SUB       1 1 2
    4  [3]  SETTABLE  0 -1 1  ; "health" -
    5  [4]  RETURN    0 1

The number in brackets is the line in the source. The numbers after each step are registers, which are numbered places for values. Register 0 holds the parameter target.

1. Get the field "health" of target and put it into register 1.
2. Put damage into register 2. It is a variable from outside of the function, which Lua calls an upvalue.
3. Subtract register 2 from register 1 and put the result into register 1.
4. Store register 1 in the field "health".
5. Return.

A negative number points into the list of constants, which contains all numbers and texts of the function. Here, -1 is the text "health".

This is how we read EA's scripts. We made one long list of all of them and search in it, for example for each place where a certain function is called.

# Why we do not decompile

A decompiler tries to turn bytecode back into source. ReCap's server used such decompiled scripts at first. The result is easy to read but not always right, and a small mistake in one of a thousand scripts is hard to find.

Bytecode can simply be executed, so we let Lua 5.1 run the original steps. If an ability behaves strangely, we know that the mistake is in our engine functions, or that EA made it.

# The file format

A compiled script starts with 12 bytes that say how it was made. In Darkspore they are:

    1B 4C 75 61 51 00 01 04 04 04 04 00

- The first four are the character for Escape and the letters "Lua".
- 51 is the version, 5.1.
- 00 is the official format, and 01 means that small bytes come first.
- The next four are sizes in bytes, for a whole number, a text length, a step and a Lua number.
- The last 00 means that numbers may have decimals.

A normal Lua on a 64-bit computer uses 8 bytes for text lengths and for its numbers. The game was a 32-bit program and its Lua was built with numbers of 4 bytes, so our Lua refuses these files. Before loading a script, the server therefore goes through it, writes the lengths and numbers in the larger size and changes the first 12 bytes to match. The steps themselves stay the same. The code is in scriptsource.cpp.

## A number that was almost right

The small numbers had one more surprise for us. A bonus of 95 percent was shown as 94. In 4 bytes, 0.95 cannot be stored exactly, and the nearest value is a little smaller. The game multiplies it by 100, rounds to 4 bytes and gets 95 again. Our Lua calculates with 8 bytes, keeps the difference and gets 94.999999, and when the decimals are cut off, 94 is left. Now the server rounds such a number to 4 bytes first.

# Trying it

Compile the script above and look at the first bytes. You can compare them with the ones of the game:

    od -A d -t x1 hit.luac | head -1

[The source of Lua 5.1, with the format in ldump.c and lundump.c](https://www.lua.org/source/5.1/)
