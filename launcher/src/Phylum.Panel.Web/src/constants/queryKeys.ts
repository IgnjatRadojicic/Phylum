import type { PlayersQuestion } from '../models/players/PlayersDto';

export const QUERY_KEYS = {
	SESSION: ['session'],
	PHONE_SECRET: (origin: string) => ['phone-secret', origin],
	SERVER_STATUS: ['server', 'status'],
	SERVER_USAGE: ['server', 'usage'],
	SERVER_LOG: (service: string) => ['server', 'log', service],
	SETTINGS: ['settings'],
	RULES: ['rules'],
	RESTART: ['restart'],
	/** All about players: it is the beginning of the four below. */
	PLAYERS: ['players'],
	PLAYER_LIST: (question: PlayersQuestion) => ['players', 'list', question],
	PLAYER: (name: string) => ['players', 'one', name],
	BELONGINGS: (name: string) => ['players', 'belongings', name],
	EARLIER_SAVES: (name: string) => ['players', 'earlier', name],
	CATALOGUE: ['catalogue'],
	BACKUPS: ['backups'],
	FLEETS: ['fleets'],
	USERS: ['users'],
	DIARY: ['diary'],
} as const;
