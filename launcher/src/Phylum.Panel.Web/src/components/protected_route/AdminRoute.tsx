import { Outlet } from 'react-router';
import { useAuth } from '../../hooks/auth/useAuth';
import NotFoundPage from '../../pages/not_found/NotFoundPage';

/** Only spares a moderator pages that would be empty: the panel gives them none of the data either. */
export default function AdminRoute() {
	return useAuth().isAdmin ? <Outlet /> : <NotFoundPage />;
}
