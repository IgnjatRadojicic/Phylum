# What encryption is for

Everything that you send over the internet passes through devices of other people, for example the Wi-Fi in a café and the provider. Without encryption, they can read it and change it. There are three questions to ask about a connection:

1. Can others read it?
2. Would I notice if it was changed?
3. Am I talking to the right computer?

The third one is easily forgotten. A connection can be encrypted perfectly and still lead to the wrong person.

# Hashes, keys and certificates

A hash is a short number that is calculated from data of any size. The same data always gives the same hash, and if you change a single letter, the result is completely different. You can use it to check whether a download is complete, or to compare two large files.

A key pair consists of a private key and a public key that belong together. The private key stays with you, and the public one can be seen by all. With the private key you can sign something, and with the public key others can check that the signature is yours.

A certificate is a public key with a name on it, for example "github.com". On the web, companies called certificate authorities sign these after checking who owns the name, and your browser has a list of the ones it trusts.

# Learning it with OpenSSL

OpenSSL is a library for encryption that a large part of the internet uses, and it also comes as a program for the terminal. The next commands show all of the above in a few minutes.

First you make a key pair and take the public key out of it:

    openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out key.pem
    openssl pkey -in key.pem -pubout -out public.pem

Then you write a note, sign it and check the signature:

    echo hello > note.txt
    openssl dgst -sha256 -sign key.pem -out note.sig note.txt
    openssl dgst -sha256 -verify public.pem -signature note.sig note.txt

The answer is "Verified OK". Now change one letter in note.txt and run the last command again. It says "Verification failure", because the signature belongs to the old text.

You can also look at the encryption of a website:

    openssl s_client -connect github.com:443 -brief

It shows the protocol, which should be TLS 1.3, and the name in the certificate.

[The documentation of OpenSSL](https://docs.openssl.org/)

# Why our server uses old encryption

Darkspore is from 2011 and connects with SSL 3.0, the ancestor of today's TLS, and with RC4, an old way to encrypt. Both can be broken today, and OpenSSL is normally built without them. We therefore build OpenSSL 3.5.10 ourselves and switch the old parts on again:

    enable-ssl3 enable-ssl3-method enable-weak-ssl-ciphers

OpenSSL 3 keeps old ciphers such as RC4 in a part of its own, the legacy provider, and our server loads it when it starts. We stay on version 3.5, because it gets fixes until April 2030 and version 4.0 does not know SSL 3.0 anymore.

Please do not copy these settings into another project. They are only acceptable here because the game and the server run on the same computer, so nothing of it travels through a network. The key for this connection is even in our public code, which would be a serious mistake anywhere else.

It also means that you should not open the ports of the game server to the internet. When you play with friends, the two launchers put modern encryption around everything. How that works is on the next page, "Playing with friends".

# Do not invent your own

It is tempting to write a small encryption yourself, because the first version always seems to work. The mistakes only show when an attacker looks for them. We use libraries that have been examined by many specialists, and we keep our own part as small as possible.
