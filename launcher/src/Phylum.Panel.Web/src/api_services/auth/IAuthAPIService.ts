import type { SetupForm, SignInCodeForm, SignInForm } from '../../models/auth/AuthForms';
import type { PhoneSecretDto } from '../../models/auth/PhoneSecretDto';
import type { SessionDto } from '../../models/auth/SessionDto';

export interface IAuthAPIService {
	getSession(signal?: AbortSignal): Promise<SessionDto>;
	getPhoneSecret(signal?: AbortSignal): Promise<PhoneSecretDto>;
	/** Gives the emergency codes. */
	setUp(form: SetupForm, packed: string): Promise<string[]>;
	signIn(form: SignInForm): Promise<void>;
	giveCode(form: SignInCodeForm): Promise<void>;
	signOut(): Promise<void>;
}
