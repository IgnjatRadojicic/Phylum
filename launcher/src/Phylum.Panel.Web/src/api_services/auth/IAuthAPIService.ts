import type { SignInCodeForm, SignInForm } from '../../models/auth/AuthForms';
import type { NewAccountDto } from '../../models/auth/NewAccountDto';
import type { PhoneSecretDto } from '../../models/auth/PhoneSecretDto';
import type { SessionDto } from '../../models/auth/SessionDto';

export interface IAuthAPIService {
	getSession(signal?: AbortSignal): Promise<SessionDto>;
	getSetupSecret(signal?: AbortSignal): Promise<PhoneSecretDto>;
	/** Makes the first account, and gives its emergency codes. */
	setUp(setupCode: string, account: NewAccountDto): Promise<string[]>;
	getJoinSecret(code: string): Promise<PhoneSecretDto>;
	/** Makes an account with the code from a link, and gives its emergency codes. */
	join(code: string, account: NewAccountDto): Promise<string[]>;
	signIn(form: SignInForm): Promise<void>;
	giveCode(form: SignInCodeForm): Promise<void>;
	signOut(): Promise<void>;
}
