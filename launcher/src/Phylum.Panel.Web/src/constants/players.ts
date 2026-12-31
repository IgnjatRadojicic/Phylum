import type { ChangeKind, HistoryKind, PlayerFilter } from '../models/players/PlayersDto';

/** As many as the server puts on one. */
export const PLAYERS_ON_A_PAGE = 50;

/** How the server's answer begins once a note is stored. It says other things if it could not. */
export const NOTE_IS_KEPT = 'Written down';

/** Those who wait have no account yet, so they are a list of their own beside the filters. */
export type PlayersTab = PlayerFilter | 'Waiting';

export const PLAYERS_TABS: { id: PlayersTab; label: string }[] = [
	{ id: 'All', label: 'All' },
	{ id: 'Here', label: 'Here now' },
	{ id: 'Waiting', label: 'Waiting to join' },
	{ id: 'Banned', label: 'Banned' },
	{ id: 'Muted', label: 'Muted' },
	{ id: 'Kicked', label: 'Kicked in the last 7 days' },
];

export const HISTORY_LABELS: Record<HistoryKind, string> = {
	Kicked: 'Kicked',
	Muted: 'Muted',
	Unmuted: 'May write again',
	Banned: 'Banned',
	Unbanned: 'Ban or kick lifted',
	Allowed: 'Put on the whitelist',
	TakenOff: 'Taken off the whitelist',
	Restored: 'Got earlier progress back',
	NewCode: 'New recovery code',
	Note: 'Note',
	Unlocked: 'Hero unlocked',
	Locked: 'Hero locked',
	Granted: 'Granted',
	Taken: 'Item taken',
};

export const CHANGE_LABELS: Record<ChangeKind, string> = { GiveHero: 'Unlock', TakeHero: 'Lock', GiveHeroPick: 'Grant', GiveItem: 'Grant', TakeItem: 'Take', GiveNamedItem: 'Grant' };
