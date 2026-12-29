import { apiDelete, apiGet, apiPost } from '../../helpers/api';
import type { IUsersAPIService } from './IUsersAPIService';

export const UsersAPIService: IUsersAPIService = {
	getUsers: signal => apiGet('/users', signal),
	removeUser: name => apiDelete(`/users/${encodeURIComponent(name)}`),
	invite: note => apiPost('/users/invitations', { note }),
	takeBackInvitation: id => apiDelete(`/users/invitations/${id}`),
};
