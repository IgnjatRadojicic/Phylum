export const ROUTES = {
	OVERVIEW: '/',
	DIARY: '/diary',
	SETUP: '/setup',
	EMERGENCY_CODES: '/setup/codes',
	SIGN_IN: '/signin',
	SIGN_IN_CODE: '/signin/code',
} as const;

/** The areas in the bar at the top. */
export const NAV_ITEMS = [
	{ label: 'Overview', to: ROUTES.OVERVIEW },
	{ label: 'Diary', to: ROUTES.DIARY },
] as const;
