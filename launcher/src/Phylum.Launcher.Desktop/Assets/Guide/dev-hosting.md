# What is different on a public server

When you play alone, the server runs on your own computer and talks only to your game. A public server is open to strangers, and some of them will try to break it. The game server is written in C++ and reads messages that a changed game can fill with anything, so we expect that one day somebody finds a mistake in it.

For this reason we ask what an attacker would have after breaking in, and we try to make the answer as small as possible.

# Four programs

A public server consists of four small programs, each in its own Docker container.

- The door is the only one that the internet reaches. It speaks QUIC with the launchers and keeps the accounts, the key of the server and all progress.
- A fleet runs one game server for up to 16 players. It has no network at all.
- The panel is the page in the browser with which the admin looks after the server.
- The switch starts and stops the others for the panel.

The door passes the packets of a player on to a fleet through a socket, which is a file that two programs use to talk to each other. The fleet gets copies of the progress of those who play there and keeps them in memory. When it sends one back, the door checks whether it can be true. A player with a million DNA more than a minute ago is refused, and the old progress stays.

A fleet that was broken into can therefore spoil the game for its own players for a while. It cannot reach the accounts, the other fleets or the internet.

# Why the switch is a program of its own

To start and stop containers, a program has to talk to Docker, and whoever can do that has complete control over the computer. We did not want to give this power to the panel, because it is a website with a login.

The switch has the right to talk to Docker, but it has no network and understands only a few words, such as start, stop and restart. Somebody who takes over the panel can turn the server off, and that is all they get from the switch.

# Accounts without passwords

Each profile in the launcher has a key pair, and the connection already proves that the player has the private key. The server stores the fingerprint of the public key and needs no password that could be stolen.

If the key is lost, a recovery code gives the account to a new one. The server stores only a hash of this code, so somebody who copies the database cannot use it.

The admin's account for the panel is different, because a browser has no such key. There we use a password and a second code from an app on the phone. The password is stored as a slow hash, which makes it expensive to try millions of them.

# Who may do what

A panel has admins and moderators. A moderator can ban somebody for 30 days at most and has to give a reason. The page hides what they may not do, but that is only for convenience, because anybody can send a request to the server without using the page.

The panel therefore sends the role and the name with each order, and the door decides:

    as moderator Mia ban Silver Gecko, 7 insults others

This also gives us the history of a player, in which you can see who did what and why.

# Progress in files, numbers in the database

The progress of a player is a file, as it is at home. To sort 500 players by level, the server would have to open 500 files, so the door also writes the level and a few other numbers into a database each time a file comes back.

The rule is that these copies are only shown. They are never read back into the game, so a mistake in them cannot cost anyone their progress.

# Going back to a backup

The panel can only talk to a server that is running, but a backup can only be put back while nothing uses the files. We solved this with a note. The door writes down which backup is wanted, restarts, and puts it back before it opens anything.

Our first version looked right and had two mistakes. The progress was the old one, but the accounts were still the new ones, because the program had kept the old database file open. On Linux, a file that is open continues to exist even after it was moved away. The other mistake was that a power cut at the wrong moment could have left a server without accounts. Now the door notes that it has begun, and if it finds this note at the next start, it puts everything back as it was.

# What we learned while building it

- Protect every way in. We hid the times when players were online from moderators, and the same times were still in the log that they could read.
- Look at what happens when something is broken. One damaged file stopped the whole server at each start, because the program that read all files gave up at the first bad one.
- A test must not do the work of the program. Ours closed the database itself, so it did not notice that the program forgot to.
- Let somebody else look for mistakes. A review found 17 of them after all our tests had passed.

The file docs/hosting.md explains how to set up a server, and docs/gamerules.md lists the rules that an admin can change.

[Hosting a server](https://github.com/IgnjatRadojicic/Phylum/blob/main/docs/hosting.md)
