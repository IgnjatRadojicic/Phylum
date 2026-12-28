# Addresses

An IP address says which computer you mean. A computer has several of them at once, because it gets one in each network that it is part of.

- 127.0.0.1, also called localhost, is the computer itself. It can never be reached from outside. When you play alone, our server listens there.
- Addresses such as 192.168.1.20 or 10.0.0.5 are private. They are valid inside one home network, and millions of homes use the same ones.
- Most other addresses are public. Your home usually has one of these for all devices together, and it belongs to the router.
- 0.0.0.0 is no real place. A program uses it when it wants to listen on all addresses of the computer.

## A mistake that shows the difference

In version 0.1.4, the START button did nothing on a Windows laptop. The game had told our server that its computer was 172.20.10.3, and the server answered that the level was waiting at that address. The level, however, was only listening on 127.0.0.1. Both addresses belonged to the same laptop, but a program that listens on one of them does not hear the other.

Our tests had not found this, because they ran without a network, and there the game names 127.0.0.1. Since then, the server ignores what the game says about its own address. It uses the address at which the game has reached it, because that one is known to work.

# Ports

A port is a number up to 65535 that says which program on the computer you mean. If the address is a house, the port is one of its doors. Only one program can use a door at a time, so two servers on the same port do not work.

You can see which programs are listening on your computer. The first command is for Linux, the second for PowerShell on Windows:

    ss -ltnup
    Get-NetTCPConnection -State Listen

# TCP and UDP

Both carry data between two programs, and they differ in what happens when something is lost on the way.

TCP is like a phone call. Everything arrives, and in the right order. If a part is lost, it is sent again, and all that comes after it has to wait. This is right for signing in or loading a page.

UDP is like postcards. Each packet travels alone, and it may be lost or arrive after a later one. Nothing waits. This is right for a fight, because the position of an enemy from half a second ago is of no use anymore.

# Routers and NAT

Your home has one public address, but several devices. The router solves this with network address translation, or NAT. When your computer sends something out, the router writes its own address on it and remembers who asked. The answer then finds its way back.

The other direction is the problem. If a packet from a stranger arrives, the router does not know which device it is for, so it throws it away. This is why only the friend who opens a server has to do something, while the one who joins does not.

- Port forwarding means that you tell the router by hand where such packets go, for example "UDP port 42200 goes to this computer".
- With UPnP, a program asks the router to do this. Phylum tries it first. It asks for one hour at a time, so the port closes again even if the launcher crashes.
- A private network such as Tailscale connects both computers, and the router does not matter anymore.

Some internet providers put a second NAT in front of your router, which is called CGNAT. This is common for phone hotspots. You cannot change the settings of that second router, so a server behind it cannot be reached from outside without a tool like Tailscale.

# Firewalls

A firewall decides which packets may come in at all, also from inside your home. A rule can be narrow, for example only one port and only from one address. On Linux with ufw:

    sudo ufw allow from 192.168.1.30 to any port 42200 proto udp

A firewall does not encrypt anything. It decides who may talk to your computer, but it does not stop others from listening on the way. That is the topic of "Encryption and OpenSSL".

# Trying it

Python contains a small web server, so you can try this in two terminals. Start the first command in one and the second in the other:

    python3 -m http.server 5000 --bind 127.0.0.1
    curl http://127.0.0.1:5000

The second one prints a list of the files in the folder where you have started the server. Now replace 127.0.0.1 in it with the address of your computer in your home network. The connection is refused, for the same reason as in our mistake above.

After that, start the server with 0.0.0.0 in place of 127.0.0.1 and try both addresses again. Both work now, and so would another computer in your home, so stop the server with Ctrl+C when you are done.
