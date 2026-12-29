# My friend cannot reach my server

First check that both of you have the same version of Phylum. You see it at the bottom left.

Then look at the page of your open server. It says which ways your code leads to you, for example through the internet or through Tailscale. For a friend outside your home, one of these has to work:

1. Your router opens the way by itself. Then you do not have to do anything.
2. You open UDP port 42200 in the settings of your router and lead it to your computer. A port is like a numbered door, and Phylum waits behind this one.
3. You both use Tailscale, which works without the router.

If your computer has a firewall, it has to allow the same port. On Windows, click "Allow" when Windows asks. On Linux with ufw, the command is:

    sudo ufw allow 42200/udp

A server on a phone's hotspot cannot be reached from outside, because the phone company shares one address among many customers. Joining from a hotspot works, so let your friend open the server, or use Tailscale.

# My friend's server is open, but Phylum says it is not reachable

Phylum remembers where it reached your friend the last time. If their internet address has changed since then, it looks in the wrong place. Many providers do this from time to time.

Ask your friend for the code of their open server, click "Add friend" and join with it once. Phylum then knows the new address, and "Join" works again.

If this happens often, use Tailscale, because the addresses there normally stay the same.

# Setting up Tailscale

Tailscale puts your computers into a small private network, much like the one in your home, although they are in different places. It is free for personal use, and it helps when a router cannot be opened.

1. Both of you install Tailscale and sign in.

[Download Tailscale](https://tailscale.com/download)

2. On Linux, start it with these two commands. The second one shows a link for signing in.

    sudo systemctl enable --now tailscaled
    sudo tailscale up

3. The host opens the page with their computers, clicks the three dots beside their own computer and chooses "Share". Send that link to your friend, who opens it and accepts.

[Your computers in Tailscale](https://login.tailscale.com/admin/machines)

4. Your friend checks the connection. This command has to list the host's computer:

    tailscale status

5. This command has to answer with "pong". Put in the name from the list:

    tailscale ping NAME

6. Only now the host opens the server in Phylum. If it was open before, close it and open it again, because the code has to contain the new address. The page of the server then says "Tailscale or a similar network".

# A public server does not let me in

Phylum shows the reason. These are the usual ones:

- The server only lets in players on its list. The admin can now see that you want to join, so ask them to add you and try again later.
- An admin has sent you home or banned you. Phylum shows the reason if they wrote one, and how long you have to wait.
- Another player has your name on this server. Choose another one, which is only used there.
- The server and your launcher have different versions. Look for an update under "Settings". If there is none, the server is the older one, and its admin has to update it.
- "This server has changed" means that it has another key than at your first visit. Ask the admin whether they have set it up again. If they have not, stay away, because another computer may be posing as the server.

# I have lost my account on a public server

Your account belongs to the key in your profile. If you still have the file from "Export", bring the profile back with it, and you have your account again.

If not, you need the recovery code that Phylum showed you at your first visit. Open "Multiplayer", click "I have lost my account" below the server and type the code. The account then belongs to the profile that you use now, and you get a new code, because the old one is used up.

Without the key and the code, nobody can give you the account back, and this includes the admin.

# I do not see my friend in the game

You see each other once you are in one party. Open the Social window on the ship, choose the "Lobby" tab and click "Invite" beside your friend's name.

If the tab is empty, the host has an older version of Phylum.

# The game does not start

- "Darkspore is still open from before" means that an earlier game is still running. Close it and try again. If you do not see it, restart your computer.
- "One of Darkspore's files cannot be read" means that a file is damaged. In Steam, right-click Darkspore, then choose "Properties", "Installed Files" and "Verify integrity of game files".
- On Linux you need "Proton Experimental". You find it in Steam under "Tools".
- If the game closes right after the start on Linux, 32-bit libraries are probably missing. The download page of Phylum has the command for your system.
- The portable version for Windows needs Microsoft's C++ runtime. The normal setup installs it for you.

# The game does not take my clicks

On Linux with several monitors, this can happen when the game opens on the second one. Start it on the main monitor.

# I see a login form

Wait a moment and do not register. Phylum signs you in by itself.

# I have less than before a visit

Phylum tells you when you come back from a friend with less than you had, and offers to bring the old progress back. You can also do it later under "Profiles", "Restore".

# Reporting a problem

Open "Settings" and click "Save logs". Attach the file to your report and write what you did just before it happened.

[Report a problem](https://github.com/IgnjatRadojicic/Phylum/issues)
