import type { SessionDto } from '../../models/auth/SessionDto';

/** "codes" is known only to this page: the account is made, and its emergency codes are on the screen for the only time. */
export type AuthStage = SessionDto['stage'] | 'codes';

export interface AuthContextType {
	/** Undefined until the panel has answered for the first time. */
	stage: AuthStage | undefined;
	name: string | null;
	/** Only for what the page shows. What somebody may do, the panel checks with each request. */
	isAdmin: boolean;
	error: Error | null;
	emergencyCodes: string[] | null;
	showEmergencyCodes: (codes: string[]) => void;
	forgetEmergencyCodes: () => void;
}
