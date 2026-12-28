# Why a game has scripts

Lua is a small programming language that is made to live inside other programs. The engine of a game is often written in C++, which is fast but slow to build. The rules that change often, such as what an ability does, are written in a script, so a designer can change a number and try it at once.

Darkspore has about a thousand scripts, for abilities, effects, enemies and objectives. They are written in Lua 5.1, a version from 2006. The version matters, because later ones changed the language and cannot run the compiled scripts of 5.1.

# The language in five minutes

This small script contains most of what you need at the beginning:

    local damage = 10

    function Hit(target)
        target.health = target.health - damage
    end

    local enemy = { name = "Test", health = 50 }
    Hit(enemy)
    print(enemy.name, enemy.health)

This prints "Test" and 40. Three things are different from most languages:

- A table, written with curly brackets, is the only structure. It is used as a list, as a dictionary and as an object.
- Without the word local, a variable is global and can be seen by all scripts. Forgetting it is a common mistake.
- Lists start at 1.

To try it yourself, install the package lua5.1 on Debian or Ubuntu and run "lua5.1 test.lua".

# Coroutines

An ability takes time. The hero swings the weapon, half a second later the hit lands, and an effect runs for some seconds more. If the script simply waited, the whole server would stand still.

Lua has coroutines for this. A coroutine is a function that can stop in the middle and continue later from the same place.

    local cast = coroutine.create(function()
        print("swing")
        coroutine.yield(0.5)
        print("hit")
    end)

    local ok, wait = coroutine.resume(cast)
    print("the server does other things for", wait)
    coroutine.resume(cast)

The output is "swing", then the line of the server with 0.5, then "hit". In our server, each ability that is running is such a coroutine. When a script calls nThread.WaitForXSeconds, the coroutine stops, and the server continues it when the time is over.

The game counts time in steps of 50 milliseconds. Some scripts yield without a time, which means "continue in the next step". Our server looks at the scripts more often than that, so it has to wait for the next step on purpose. Otherwise everything that counts steps would run too fast.

# Functions that C++ provides

A script cannot do much alone. When it wants to deal damage or find enemies nearby, it calls a function of the engine. These functions were part of EA's server, so we have to write them. Their names begin with a small n, for example nGameObject, nAbility and nThread.

This is how a function in C++ becomes visible in Lua, with the library sol2:

    sol::state lua;
    lua.open_libraries(sol::lib::base);
    lua["nExample"] = lua.create_table_with(
        "Double", [](double value) { return value * 2; });
    lua.script("print(nExample.Double(21))");

The file scriptapi.cpp does this for the whole server. It only translates between the two languages, and the real work is done in small C++ classes that can be tested alone.

## How we know what a function should do

The name helps, and so do the places where scripts use it. If 30 scripts pass a radius and then walk through the result as a list, it is quite clear what the function returns. A tool compares each call in the scripts with what our server provides. It reports functions that are missing, and those that take too few values.

You can let the server try all scripts without starting the game:

    recap_server --check-scripts

# When a script is wrong

Some of EA's scripts contain mistakes that EA corrected later. We do not change the files. After loading, the server lays a small correction over the script, and each one is listed with its reason in docs/corrections.md.

[The Lua 5.1 manual](https://www.lua.org/manual/5.1/)

[Programming in Lua, written for this version](https://www.lua.org/pil/contents.html)
