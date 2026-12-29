export interface SetupForm {
	setupCode: string;
	name: string;
	password: string;
	phoneCode: string;
}

export interface SignInForm {
	name: string;
	password: string;
}

export interface SignInCodeForm {
	code: string;
}
