# How you play with friends

One of you opens a server and the others join it with a code. The player who opens it is called the host, and the server runs on their computer for as long as Phylum is open there.

Your game never talks to the internet directly. It talks to Phylum on your own computer, Phylum sends everything to the Phylum of your friend, and that one passes it on to the server.

## Opening a server

1. Click "Open to friends", then "Open server".
2. Copy the code and send it to your friends in a private message. One code works for all of them.
3. Phylum asks you before it lets a friend in. Choose "Add friend" if they should need no code the next time.

## Joining

1. Open "Friends", click "Add friend", paste the code and click "Join".
2. Wait until your friend has let you in. The game then starts by itself.
3. On the ship, open the Social window. The "Lobby" tab shows who is on the server, and there you can invite your friend into your party. You see each other once you are in one party.

## Friends

When you click "Add friend", you are friends on both sides, and each of you sees the other on the Friends page. From then on, you click "Join" beside the name of your friend, and the code is no longer needed. The host is still asked each time.

If you only want to play with this player today, choose "Let in once". They can then come back until you close your server, and they are not added to your friends.

The page shows whether the server of a friend is open. It cannot show whether your friend is at the computer, because there is no central server that knows this.

"Remove" ends the friendship on both sides. If your friend is on your server at that moment, they go home with their progress. They see it the next time they want to join you.

The list belongs to your profile on this computer. The friends list in the game's Social window is a different one.

## What happens to your progress

Your heroes come along to your friend's server. Your progress is sent back to you while you play and once more when you leave.

# What is protected

The connection between you and your friend is encrypted, which means that others on the way cannot read it. Phylum also checks that it has reached the right computer, because the code contains a fingerprint of your friend's key.

A code works until you close your server. It contains your internet address, so do not post it in public. If it got into the wrong hands, click "Replace code", and the old one stops working at once. Friends who were in before can still come back.

A guest reaches the game server and nothing else on the host's computer. The other way around, the host's server decides what happens to your heroes while you visit. For this reason Phylum keeps a copy of your progress from before each visit, and you find it under "Profiles", "Restore".

# What Phylum sends to the internet

- It asks GitHub whether there is a new version.
- When you open a server, it needs your internet address. If your router does not tell it, Phylum asks a server of Cloudflare, or one of Google if Cloudflare does not answer.
- While the Friends page is open, it calls the computers of your friends every 30 seconds to see whether their servers are open. A friend could learn your internet address from this, as they do when you visit them.
- When you join a public server, its admin can see your internet address and when you were there. Your list of servers on the Multiplayer page contacts none of them until you click "Join".
- There are no statistics, and no reports are sent. "Save logs" only writes a file on your computer, and you decide whether you send it to us. Your user name, the name of your computer and internet addresses are taken out of it.
