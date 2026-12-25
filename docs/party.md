# The party

Players who stay together on the ship and fly together, at most four. The game calls it a playgroup (Blaze component 6).
`Parties` keeps who is in which, `PlaygroupsComponent` answers the client, and `MessagingComponent` carries the invites.

## Inviting

1. The one who invites gets a party first, if they have none (`createPlaygroup`).
2. The invite is a message of type 1 to the other player, with the party's number in attribute `0xB0001`. The server keeps
   it for two minutes. Without one nobody gets in: the number alone is worth nothing.
3. Accept is `joinPlaygroup`. Decline is a message of type 0 with one digit. `6` takes an invite back, and `3` is told
   after joining.
4. Everybody hears who came or left. When the leader goes, the one who has been there longest leads.

**The Social window's button does not work in the game as it was shipped** (5.3.0.127). The page hands over the player's
name, but the client turns it into a number first (`0x447395`), gets 0 and gives up without a word. The page says
"You have invited" all the same. `/invite NAME` in the chat goes another way, and works. The server cannot mend that: nothing is ever sent.

## Where everybody is

Each client says over and over which room its player is in (`updateUserSessionClientData`, `PresenceInfo`): 3 the heroes, 4
navigation, 5 a mission. The server passes on each change to the party. The leader's client starts a mission only when it
knows that all are in 4, and otherwise says "All party members need to be in Navigation". It also needs this for the READY
under the portraits.

Nobody is told another player's address: all play goes over the server.

## Starting

The leader asks for a match (`resetDedicatedServer`). `GameManagerComponent::TakeAlong` puts the members who are not in
another match in it too, and each gets NotifyGameSetup with the party as the reason (`REAS` 2). That alone makes their client
follow. After that nobody else can come in.

In the match each client leaves the party and makes a new one with the match's number, and all end up in the same one.
Which one a player is in they tell with the attribute `PlaygroupKey`, and the server passes that on.
