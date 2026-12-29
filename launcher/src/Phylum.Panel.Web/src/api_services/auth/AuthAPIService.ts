import { apiGet, apiPost } from '../../helpers/api';
import type { IAuthAPIService } from './IAuthAPIService';

export const AuthAPIService: IAuthAPIService = {
	getSession: signal => apiGet('/me', signal),
	getSetupSecret: signal => apiGet('/setup', signal),
	setUp: (setupCode, account) => apiPost('/setup', { setupCode, account }),
	getJoinSecret: code => apiPost('/join/phone', { code }),
	join: (code, account) => apiPost('/join', { code, account }),
	signIn: form => apiPost('/signin', form),
	giveCode: form => apiPost('/signin/code', form),
	signOut: () => apiPost('/signout'),
};
