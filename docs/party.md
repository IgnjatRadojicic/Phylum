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

Of `/invite NAME` the client takes only the first word. So the server takes the one signed-in player whose name begins with it
(`FindTypedName`), and nobody if there are two.

## The lobby

Everybody on a server is in one room (`RoomManager::FindLobby`): they see each other in the Social window's Lobby tab, talk with
`/lobby`, which is what the chat does when nothing else is chosen, and invite by the button there.

1. The client asks for any room of a category (`joinRoom` with `RMID` 0). It picks the category by its region, so on one server
   it is always the same.
2. It hears of the room first (`NotifyRoomAdded`), then gets the answer. **The answer's fields have to be in the order of the
   alphabet.** They were not, so the client never read which room it was in, said "You must be on your ship to use /lobby",
   and the tab stayed empty. It looks for the view, the category in it, and the room in that (`0xc33020`).
3. Then all hear of each other: who somebody is (`UserAdded`), and that they are in the room (`NotifyRoomMemberJoined`).
4. When a level starts, the client leaves the room by itself (`leaveRoom`), and joins again on the ship. In a level the chat is for
   those who play there.

A room takes 250. A message goes to all who are in it, except those who ignore the sender.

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
Those who fly along are not told that a member left the ship's party for that of the match (`PlaygroupsComponent::Leave`): with three
players it said "has left the party" about somebody who was still there.
Who then stays behind after all, as their game cannot reach the level, hears of it when the match lets them go or sends them home (`StayBehind`): else
their game would go on waiting for a party that is gone.
Whose client asks first is chance, so the host of the match is made its leader (`Parties::SetLeader`).

The host's client asks for that party twice in the same moment. The second time the answer is "already in one"
(`PLAYGROUPS_ERR_ALREADY_IN_GROUP`). With every yes the client keeps one more party of the same number, writes into the one
and reads from the other.

## Going home

After a won mission each player chooses between flying on and collecting. To the one who collects the server says whether the
party stays together (`ChainVoteMsgs` 2). The client notes that about itself (`StayInParty`), and leaves the party on the way
out of the match if it does not find a yes there (0x51c1d0). The answer is yes as long as nobody of a shared mission has
chosen a squad for the next one (`Server::IsPartyGoingHome`). Darkspin always says no, so there every party ends with its
first mission.

If one collects and another flies on only after that, the party stays as it is, with one of them on the ship.

## Coming back

When a player's connection breaks in the middle of a level, the others play on. The heroes leave the level, and the place in
the match is kept (`MatchRoster::SetAway`) with the player's record and the health of the heroes (`AbsentPlayers`), until the
level is won or lost. Whoever has no living hero left, or leaves on purpose, does not come back.

1. The account that the client loads at sign-in names the match (`current_game_id`), and the client joins it by itself.
2. After its hello it goes past the ship's pages (`Server::WelcomeBack`). It needs the records of all players before the
   party is called complete, as in Darkspin. Its first ping shows that it has read them; only then is it told to load.
3. It reports its steps (status 2, 4, 8), and goes on only when it sees that all players are that far, itself too. The steps
   are bits: whoever is at 8 must still show 4, or the others wait forever. So each of its reports is answered with
   everybody's state (`Server::DescribeParty`). Until it has loaded it is kept apart (`mReturning`) and is told nothing that
   is meant for all: it would hear of objects it does not have.
4. `Instance::BringBack` tells it of all there is (`ShowWorld`), and the hero lands beside a friend, as hurt as before.
   Cooldowns and running effects on the hero are gone. Drops lie where they landed; shots in the air are left out.
5. Last, the player and the party see each other (`PlaygroupsComponent::ComeBack`). The player is in the party of the match
   from sign-in on, but "arriving" (`PartyMember::isArriving`): at the login page the client crashes on the first other
   member it shows (0x444340). It cannot be moved from one party to another later: the client shows only what happens in a
   party that it has asked for itself (0xc2eaf0, 0xc2ec10).

Two things about a network that fails while the game goes on:

- The match gives a silent game up after 30 seconds. That game does not notice while its player stays signed in, and showed a
  level in which nothing moved for half an hour. So the server ends the sign-in connection too (`SignOutLost`): the game says
  that the connection is lost, and its CONNECT button leads back into the level.
- That game signs off over the web first (`api.account.logout`), often before the match has noticed anything. The player's
  record must stay loaded then (`User::IsInMatch`). It was read again from the file, so the kept place was noted in one
  record, and the client was shown the other.

The host of the match comes back in the same way, but their client then also asks to start the match (`finalizeGameCreation`).
A match is started once only (`Instance::Start`): a second start threw away the level in which the others were playing.

A record that is told in full must hold the three heroes in full too (`Player::Describe`). The bar with the heroes crashes the
client if one of them has no looks (0x41f950).

## Friends, and people one does not want to hear from

Two lists (Blaze component 0x19), kept in the account (`Contacts`). A friend is told when the player signs in or goes. Only
somebody who is signed in can be put on a list, for the server knows no others by name.

A client drops every chat message from somebody on its ignore list, and it gets its own messages back from the server too. So
a player must never be on their own: they would not see what they wrote.

## What a guest's game may not do

A guest can run a changed game, so nothing it sends is taken on trust:

- **Steps** (`PartySteps::Reach`) count only when the match is at them, but a squad may be chosen while a friend still
  connects. A squad chosen in the middle of a level would start the two minutes for everybody else.
- **A second connection of the same player** counts as one who comes back while others play. The first one is lost.
- **The level's port** takes connections only from where the players are signed in, and hangs up after ten seconds on one
  that does not say who it is.
- **Requests** are read through `RequestField`: what is missing or something else is zero or empty. rapidjson does not check in
  a release build, and one odd message ended the server.
- **Answers** wait in a queue for each client (`Client::flush`). All players share the network's thread, and one game that does
  not read must not stop it. Above 4 MB it is hung up on.
- **Where the level is**: the leader's game names its own address, often 127.0.0.1. The others are told the address at which
  they reach the server themselves (`GameManagerComponent::DescribeTo`).

A place that is kept is given up when the match ends, however it ends (`GameManagerComponent::SendHome`). Whoever is still on
the way back lands on their ship.
