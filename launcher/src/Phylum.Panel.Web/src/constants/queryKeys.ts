export const QUERY_KEYS = {
	SESSION: ['session'],
	PHONE_SECRET: (origin: string) => ['phone-secret', origin],
	SERVER_STATUS: ['server', 'status'],
	SERVER_USAGE: ['server', 'usage'],
	SERVER_LOG: (service: string) => ['server', 'log', service],
	SETTINGS: ['settings'],
	USERS: ['users'],
	DIARY: ['diary'],
} as const;
