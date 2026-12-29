export const QUERY_KEYS = {
	SESSION: ['session'],
	PHONE_SECRET: (origin: string) => ['phone-secret', origin],
	SERVER_STATUS: ['server', 'status'],
	SERVER_USAGE: ['server', 'usage'],
	SERVER_LOG: (service: string) => ['server', 'log', service],
	SETTINGS: ['settings'],
	RULES: ['rules'],
	RESTART: ['restart'],
	/** All about players: it is the beginning of the two below. */
	PLAYERS: ['players'],
	PLAYER_LIST: (search: string) => ['players', 'list', search],
	EARLIER_SAVES: (name: string) => ['players', 'earlier', name],
	USERS: ['users'],
	DIARY: ['diary'],
} as const;
