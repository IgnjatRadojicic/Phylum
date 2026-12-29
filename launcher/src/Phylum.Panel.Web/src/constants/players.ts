import type { HistoryKind, PlayerFilter } from '../models/players/PlayersDto';

/** As many as the server puts on one. */
export const PLAYERS_ON_A_PAGE = 50;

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
	Unbanned: 'Ban lifted',
	Allowed: 'Put on the whitelist',
	TakenOff: 'Taken off the whitelist',
	Restored: 'Got earlier progress back',
	NewCode: 'New recovery code',
	Note: 'Note',
};
