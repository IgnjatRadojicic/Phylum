export interface NewAccountForm {
	name: string;
	password: string;
	phoneCode: string;
}

export interface SetupForm extends NewAccountForm {
	setupCode: string;
}

export interface SignInForm {
	name: string;
	password: string;
}

export interface SignInCodeForm {
	code: string;
}
