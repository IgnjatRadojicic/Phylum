import type { NewInvitationDto, UsersDto } from '../../models/users/UsersDto';

export interface IUsersAPIService {
	getUsers(signal?: AbortSignal): Promise<UsersDto>;
	removeUser(name: string): Promise<void>;
	/** @param note Whom it is for. */
	invite(note: string): Promise<NewInvitationDto>;
	takeBackInvitation(id: number): Promise<void>;
}
