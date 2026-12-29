import { apiGet, apiPost } from '../../helpers/api';
import type { IAuthAPIService } from './IAuthAPIService';

export const AuthAPIService: IAuthAPIService = {
	getSession: signal => apiGet('/me', signal),
	getPhoneSecret: signal => apiGet('/setup', signal),
	setUp: (form, packed) => apiPost('/setup', { ...form, packed }),
	signIn: form => apiPost('/signin', form),
	giveCode: form => apiPost('/signin/code', form),
	signOut: () => apiPost('/signout'),
};
