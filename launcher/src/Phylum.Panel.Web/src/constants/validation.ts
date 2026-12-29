// Only so that the browser can tell at once. What counts is checked by the panel (PanelApp.cs)
export const VALIDATION = {
	NAME_MAX: 32,
	PASSWORD_MIN: 12,
	PASSWORD_MAX: 200,
	SETUP_CODE_MAX: 20,
	PHONE_CODE_MAX: 7,
	SIGN_IN_CODE_MAX: 20,
	NOTE_MAX: 64,
} as const;
