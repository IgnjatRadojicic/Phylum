# Development commands

These commands make it quicker to test something in the game. You can jump to the place that you changed, for example, and do not have to fight your way there.

They are off by default, and the launcher does not turn them on. You need a server that you start yourself, with this line in its config.xml:

    <config key="DEV_COMMANDS" value="true" />

On a planet, type the command into the chat with an exclamation mark before it, such as !god. Only the player who started the level can do this. You can also send a command from a terminal on the same computer, without the exclamation mark. The number is the SERVER_HTTP_PORT from config.xml, which is 8081 if you have not changed it.

    curl --data "tp BossSecurityTeleporter" http://127.0.0.1:8081/dev/command

Leave them off on a server where others play.

## Your squad

- god [on or off]. Enemies still hit your heroes, but take no health from them.
- tough [TIMES]. Your squad has that many times its health, or 10 times without a number. "tough 1" ends it.
- free [on or off]. Abilities cost no power and have no cooldown.
- heal. The whole squad gets full health and power, also dead heroes.
- unlock. You get all abilities, the crystals and Overdrive, which a new player only gets on the first levels.
- tp X Y Z, or tp NAME [NUMBER]. Your hero goes to a place, or to an object with this name.
- use. Your hero goes to the nearest obelisk, switch or item and uses it.
- bot easy, normal, hard or off. A bot plays your heroes.

## Enemies and items

- freeze [on or off]. Enemies stop thinking.
- kill [RADIUS]. Every enemy dies, or only those within the radius.
- hurt PERCENT [RADIUS]. Every enemy loses this share of its full health, but does not die. This helps with bosses that change when they are hurt.
- spawn NOUN [COUNT]. Up to 12 creatures appear around your hero. A noun is the name of a creature in the game's files.
- modify MODIFIER. The nearest enemy gets this modifier. EliteCreateModifier, for example, makes it an elite.
- effect NAME. Shows an effect on your hero, such as status_enraged.
- drop item, crystal, dna or revival [COUNT]. Drops what an enemy of this level could drop.
- round SECONDS. So much time is left of a round in an arena.

## Looking around

- where [OBJECT]. Shows the place of your hero and the nearest enemies, or of one object.
- find NAME. Shows the objects with this name.
- help. Shows all commands.

If several players are on the planet, "as NAME COMMAND" gives the command for the hero of that player.

Each command leaves a line with DEV in the server's log, so you can see later that a test was helped.

[All details](https://github.com/IgnjatRadojicic/Phylum/blob/main/docs/devcommands.md)
