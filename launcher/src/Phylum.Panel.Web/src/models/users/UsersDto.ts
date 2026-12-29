import type { Role } from '../auth/SessionDto';

export interface UserDto {
	name: string;
	role: Role;
	lastSignInAt: string | null;
}

/** A link that nobody has used yet. */
export interface InvitationDto {
	id: number;
	note: string;
	madeBy: string;
	endsAt: string;
}

export interface UsersDto {
	users: UserDto[];
	invitations: InvitationDto[];
}

export interface NewInvitationDto {
	/** Told only this once. */
	code: string;
	/** Where the panel is on the internet. Null: only where this page is. */
	origin: string | null;
	endsAt: string;
}
