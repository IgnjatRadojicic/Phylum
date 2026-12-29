# How the game finds our server

Darkspore still asks for the addresses of EA's servers, for example gosredirector.ea.com. Our helper runs inside the game and replaces the Windows function that looks up such names. Whatever the game asks for, the answer is 127.0.0.1, which is your own computer.

Some ports can already be in use on your computer. For this reason, the launcher tells the helper which port to use in place of which:

    PHYLUM_PORTS=80=8081,42127=42127

All of this happens in the memory of the running game. The files on your disk are not changed.

# The doors of the server

The game talks to more than one server, because EA had split the work. Ours is a single program that plays all of these roles.

- 42127, TCP: the redirector. It only tells the game where the real server is.
- 10041, TCP: signing in, parties, chat and invitations.
- 8081, TCP: web pages and the data of your account. The game asks for port 80, but on Linux ports below 1024 are normally reserved for administrators.
- 3659, UDP: the level, with every step and every hit. If several levels run at once, each one has a port of its own.
- 3660, UDP: measures how far away the server is.
- 8080, 8443, 8999, 9988 and 17502, TCP: small helpers of EA's old system.

All of them listen on 127.0.0.1 only, so other computers cannot reach the server directly. This is also true on a public server, where another program takes the connections of the players and passes them on.

# Blaze, the talk around the game

Signing in and everything about parties uses a protocol from EA that is called Blaze. A protocol is an agreement on what the bytes mean. A Blaze message starts with 12 bytes: the length, the component, the command, an error number, and the kind and number of the message. The component is the topic, for example parties, and the command is what should happen.

After that come the fields. Each one has a label of up to four letters, a type and a value. For example, the account name at the sign-in is called MAIL and the password PASS. The four letters are packed into three bytes, because letters need only six bits each here.

## The order counts

We once sent the game everything about the lobby, and it still said that you are in no lobby. There was no error message anywhere. In the end we looked into the memory of the running game and saw that one field had arrived too late. The game reads the fields from A to Z, and it skips a field that comes after a later letter. After we had put them in alphabetical order, it worked.

# RakNet, the level

A level uses RakNet, a library that was common in games at that time. It is built on UDP and adds what a game needs. For each message, you can choose whether it is sent again when it is lost, and whether it has to arrive in order. The death of an enemy has to arrive, while an old position can be lost.

The game sends what you want to do, such as "use this ability on that enemy". The server checks whether you have enough power and whether the enemy is in reach, runs the ability and tells the game the result. If the server let the game decide, a changed game could simply claim that every enemy is dead.

# How you are signed in

The game expects an account and a password. With the launcher you have neither, because it uses a ticket. This is a random word of 32 characters that works once and only for a short time.

1. The helper sees that the game has reached the server and asks the launcher for a ticket.
2. The launcher makes one and tells the server through a pipe, which is a direct line between two programs on the same computer.
3. The helper hands the ticket to the game's own login, in place of the password.
4. The server compares it, lets you in and forgets it.

The file docs/signin.md describes this in detail, docs/party.md does the same for the lobby and parties.
