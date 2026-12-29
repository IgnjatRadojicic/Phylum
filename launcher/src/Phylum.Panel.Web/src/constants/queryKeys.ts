export const QUERY_KEYS = {
	SESSION: ['session'],
	PHONE_SECRET: ['phone-secret'],
	SERVER_STATUS: ['server', 'status'],
	SERVER_USAGE: ['server', 'usage'],
	SERVER_LOG: (service: string) => ['server', 'log', service],
	DIARY: ['diary'],
} as const;
