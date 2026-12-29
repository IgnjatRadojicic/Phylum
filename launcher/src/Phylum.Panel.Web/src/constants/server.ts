/** How often each of them is asked for again, in milliseconds. */
export const POLL_INTERVAL = {
	STATUS: 3000,
	LOG: 2000,
	USAGE: 15000,
	PLAYERS: 5000,
	WHILE_UNREACHABLE: 3000,
} as const;

export const MAX_LOG_LINES = 2000;

export const DOOR = 'door';
