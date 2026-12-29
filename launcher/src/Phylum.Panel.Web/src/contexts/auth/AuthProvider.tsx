import { useMemo, useState, type ReactNode } from 'react';
import { useSession } from '../../hooks/auth/useSession';
import type { AuthContextType } from '../../types/auth/AuthContextType';
import { AuthContext } from './AuthContext';

export function AuthProvider({ children }: { children: ReactNode }) {
	const { data: session, error } = useSession();
	// Not on the setup page: that one is gone as soon as there is an account, and the codes come only once
	const [emergencyCodes, setEmergencyCodes] = useState<string[] | null>(null);

	const value = useMemo<AuthContextType>(() => ({
		stage: emergencyCodes ? 'codes' : session?.stage,
		name: session?.name ?? null,
		isAdmin: session?.role === 'Admin',
		error,
		emergencyCodes,
		showEmergencyCodes: setEmergencyCodes,
		forgetEmergencyCodes: () => setEmergencyCodes(null),
	}), [session, error, emergencyCodes]);

	return <AuthContext value={value}>{children}</AuthContext>;
}
