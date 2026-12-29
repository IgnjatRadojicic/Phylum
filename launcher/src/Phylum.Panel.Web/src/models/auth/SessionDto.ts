export type Role = 'Admin' | 'Moderator';

/** How far somebody has come on the way in. The panel decides it, never this page. */
export interface SessionDto {
	stage: 'setup' | 'signin' | 'code' | 'in';
	name: string | null;
	role: Role | null;
}
