import { Navigate, Outlet, useLocation } from 'react-router';
import { ROUTES } from '../../constants/routes';
import { useAuth } from '../../hooks/auth/useAuth';
import type { AuthStage } from '../../types/auth/AuthContextType';
import Unreachable from './Unreachable';

const STAGE_ROUTES: Record<AuthStage, string> = {
	setup: ROUTES.SETUP,
	codes: ROUTES.EMERGENCY_CODES,
	signin: ROUTES.SIGN_IN,
	code: ROUTES.SIGN_IN_CODE,
	in: ROUTES.OVERVIEW,
};

/**
 * Shows its pages only at one stage, and leads to the right place at any other. It keeps nobody out who wants to get in: the panel does that,
 * and gives no data to whoever is not signed in.
 */
export default function ProtectedRoute({ stage }: { stage: AuthStage }) {
	const { stage: current, error } = useAuth();
	const { pathname, state } = useLocation() as { pathname: string; state: { from?: string } | null };

	if (!current) return error ? <Unreachable /> : null;
	if (current === stage) return <Outlet />;

	const from = stage === 'in' ? pathname : state?.from;  // To come back to after signing in
	return <Navigate to={current === 'in' && from ? from : STAGE_ROUTES[current]} state={{ from }} replace />;
}
