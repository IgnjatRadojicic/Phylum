# The way of a packet

When you visit a friend, your game does not know about it. It talks to your own computer as always, and the two launchers carry everything between the houses.

    your game -> your launcher == internet ==> friend's launcher -> server

This has two advantages. Your friend has to open one port in place of about ten, and the game server with its old encryption is never on the internet. A stranger who finds the port meets the launcher, which lets in only people with a valid code.

# QUIC

The launchers use QUIC for this, the protocol under HTTP/3. It is built on UDP, it is always encrypted with TLS 1.3, and it offers two ways to send something over one connection.

- A stream works like TCP. We use streams for signing in, web pages and your progress. If a packet of one stream is lost, the others do not have to wait.
- A datagram works like UDP. We use datagrams for the level.

We did not write any of this ourselves. The library is MsQuic from Microsoft, which we call directly from C#, because the QUIC that comes with .NET 10 has no datagrams.

## What the encryption costs

Before we decided, we measured it on a simulated line with 80 milliseconds there and back and some lost packets. Without encryption, half of the packets were back within 80.5 milliseconds. With encryption it was 80.6.

## The size of a packet

Most networks carry packets of up to about 1500 bytes. We put the game's packets into our own, so there is less room inside. The game first tries packets of 1492 bytes and then of 1200. The larger ones would work on some lines and fail on others, so we never let them through, and the game always settles on 1200.

# The code that you send

The code looks like random letters, but it contains four things:

- the addresses at which the host may be reached,
- the fingerprint of the host's key, which is a hash of the public key,
- a secret, without which the host is not even asked,
- the time at which it ends.

It uses only small letters and digits that are hard to mix up, so there is no 0, o, 1, l or i. The last three bytes are a check. If you lose a letter while copying, the launcher notices it before it tries to connect.

# What happens when you join

1. Your launcher tries the addresses in the code one after the other.
2. Both launchers show their public key and prove that they have the private one. This is part of TLS. Your launcher compares the host's key with the fingerprint in the code and hangs up if it is a different one.
3. Your launcher sends the secret, your name and your picture. The host is asked whether to let you in.
4. Your heroes travel over as a file. The host stores them under the fingerprint of your key, apart from their own profiles.
5. The host's launcher makes a ticket for the server and sends it to you. Your game starts and signs in with it.
6. While you play, your progress comes home every 20 seconds, and once more when you leave.

The host sees the name that you typed, which could be any name. The key is different, because it is proven. This is why Phylum recognizes a returning friend by the key.

## Telling guests apart

The server connects a level with a player by the address of their computer. Through the launcher, all guests would come from 127.0.0.1, and one could pretend to be another. All addresses that begin with 127 belong to your own computer, so the host's launcher gives each guest a different one, such as 127.0.0.2 and 127.0.0.3.

# What we learned while building it

- Check the size before you read. A stranger could announce a message of 8 MB before saying who they are. Now the kind and size of a message are checked first, and unknown callers may send very little.
- Every wait needs an end. If the other launcher stops answering, yours gives up after some time and cleans up.
- Do not compare clocks. To see which copy of your progress is newer, we remember the hash of each version that was sent. The clocks of two computers can differ by minutes.
- An answer has to say what it answers. "I have stored it" was not enough on a slow line, because it could belong to an older version. Now it contains the hash.
- Encryption does not make the other side honest. The host's server decides what happens to your heroes, so your launcher keeps a copy from before each visit.

# The router

A code is only useful if packets reach the host. The launcher asks the router with UPnP to open UDP port 42200 and to tell its public address. If the router does not answer, the launcher asks a public server from which address our question arrived. This is called STUN.

If the router names an address that does not exist on the internet, there is a second router behind it. The launcher then says that friends outside cannot reach you this way.

# Public servers

Servers that run all day and have their own accounts are being built. They are not part of Phylum yet, so this page does not describe them.

[MsQuic on GitHub](https://github.com/microsoft/msquic)

[The standard for QUIC](https://www.rfc-editor.org/rfc/rfc9000)
