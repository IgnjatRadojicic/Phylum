export const ROUTES = {
	OVERVIEW: '/',
	CONSOLE: '/console',
	PLAYERS: '/players',
	PLAYER: '/players/:name',
	RULES: '/rules',
	SETTINGS: '/settings',
	BACKUPS: '/backups',
	USERS: '/users',
	DIARY: '/diary',
	SETUP: '/setup',
	JOIN: '/join',
	EMERGENCY_CODES: '/codes',
	SIGN_IN: '/signin',
	SIGN_IN_CODE: '/signin/code',
} as const;

export const toPlayer = (name: string) => `${ROUTES.PLAYERS}/${encodeURIComponent(name)}`;

interface NavItem {
	label: string;
	to: string;
	isForAdmins?: boolean;
}

/** The areas in the bar at the top. */
export const NAV_ITEMS: NavItem[] = [
	{ label: 'Overview', to: ROUTES.OVERVIEW },
	{ label: 'Players', to: ROUTES.PLAYERS },
	{ label: 'Console', to: ROUTES.CONSOLE },
	{ label: 'Game rules', to: ROUTES.RULES, isForAdmins: true },
	{ label: 'Settings', to: ROUTES.SETTINGS, isForAdmins: true },
	{ label: 'Backups', to: ROUTES.BACKUPS, isForAdmins: true },
	{ label: 'Users', to: ROUTES.USERS, isForAdmins: true },
	{ label: 'Diary', to: ROUTES.DIARY },
];
