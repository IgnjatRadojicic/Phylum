export interface Command {
	name: string;
	/** What has to follow it. */
	needs?: string;
	does: string;
}

export const COMMANDS: Command[] = [
	{ name: 'who', does: 'Who is here right now' },
	{ name: 'fleets', does: 'Who is in which fleet' },
	{ name: 'players', does: 'Everybody who has an account' },
	{ name: 'waiting', does: 'Who wants to join and is not on the whitelist' },
	{ name: 'allow', needs: 'NAME', does: 'Puts somebody on the whitelist' },
	{ name: 'invite', does: 'A code for one player, good for 24 hours' },
	{ name: 'address', does: 'What players put in to join' },
	{ name: 'remove', needs: 'NAME', does: 'Sends somebody home and takes them off the whitelist' },
	{ name: 'kick', needs: 'NAME, MINUTES REASON', does: 'Sends somebody home, who can come back after 0, 10 or 60 minutes. They read the reason' },
	{ name: 'ban', needs: 'NAME, DAYS REASON', does: 'The player reads the reason. An admin can write "forever" in place of the days' },
	{ name: 'unban', needs: 'NAME', does: 'Takes all bans back' },
	{ name: 'mute', needs: 'NAME, MINUTES REASON', does: 'They write nothing in the chat for so long' },
	{ name: 'unmute', needs: 'NAME', does: 'They may write again' },
	{ name: 'note', needs: 'NAME, TEXT', does: "Writes something down on the player's page. Players cannot read it" },
	{ name: 'unlock', needs: 'NAME, HERO', does: 'Unlocks a hero for somebody, such as Blitz Alpha. Only for admins, like the three below' },
	{ name: 'lock', needs: 'NAME, HERO', does: 'Takes the hero from them again' },
	{ name: 'grant', needs: 'NAME, WHAT', does: '"pick" for a hero of their choice, "item NUMBER LEVEL RARITY", or "named NUMBER LEVEL RARITY" for a unique item by its name' },
	{ name: 'take', needs: 'NAME, item NUMBER', does: "Takes an item. The player's page shows the numbers" },
	{ name: 'say', needs: 'TEXT', does: 'Everybody who is here reads it in the chat' },
	{ name: 'earlier', needs: 'NAME', does: 'What somebody had before their last visits, with numbers' },
	{ name: 'restore', needs: 'NAME, NUMBER', does: 'Gives them back one of those' },
	{ name: 'newcode', needs: 'NAME', does: 'A new recovery code at their next visit' },
];
