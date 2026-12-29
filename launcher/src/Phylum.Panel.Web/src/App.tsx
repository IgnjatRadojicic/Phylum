import { Route, Routes } from 'react-router';
import AppLayout from './components/layout/AppLayout';
import AuthLayout from './components/layout/AuthLayout';
import AdminRoute from './components/protected_route/AdminRoute';
import ProtectedRoute from './components/protected_route/ProtectedRoute';
import { ROUTES } from './constants/routes';
import EmergencyCodesPage from './pages/auth/EmergencyCodesPage';
import JoinPage from './pages/auth/JoinPage';
import SetupPage from './pages/auth/SetupPage';
import SignInCodePage from './pages/auth/SignInCodePage';
import SignInPage from './pages/auth/SignInPage';
import BackupsPage from './pages/backups/BackupsPage';
import ConsolePage from './pages/console/ConsolePage';
import DiaryPage from './pages/diary/DiaryPage';
import NotFoundPage from './pages/not_found/NotFoundPage';
import OverviewPage from './pages/overview/OverviewPage';
import PlayerPage from './pages/players/PlayerPage';
import PlayersPage from './pages/players/PlayersPage';
import RulesPage from './pages/rules/RulesPage';
import SettingsPage from './pages/settings/SettingsPage';
import UsersPage from './pages/users/UsersPage';

export default function App() {
	return (
		<Routes>
			<Route element={<AuthLayout />}>
				<Route path={ROUTES.JOIN} element={<JoinPage />} />
				<Route element={<ProtectedRoute stage="setup" />}><Route path={ROUTES.SETUP} element={<SetupPage />} /></Route>
				<Route element={<ProtectedRoute stage="codes" />}><Route path={ROUTES.EMERGENCY_CODES} element={<EmergencyCodesPage />} /></Route>
				<Route element={<ProtectedRoute stage="signin" />}><Route path={ROUTES.SIGN_IN} element={<SignInPage />} /></Route>
				<Route element={<ProtectedRoute stage="code" />}><Route path={ROUTES.SIGN_IN_CODE} element={<SignInCodePage />} /></Route>
			</Route>

			<Route element={<ProtectedRoute stage="in" />}>
				<Route element={<AppLayout />}>
					<Route path={ROUTES.OVERVIEW} element={<OverviewPage />} />
					<Route path={ROUTES.PLAYERS} element={<PlayersPage />} />
					<Route path={ROUTES.PLAYER} element={<PlayerPage />} />
					<Route path={ROUTES.CONSOLE} element={<ConsolePage />} />
					<Route element={<AdminRoute />}>
						<Route path={ROUTES.RULES} element={<RulesPage />} />
						<Route path={ROUTES.SETTINGS} element={<SettingsPage />} />
						<Route path={ROUTES.BACKUPS} element={<BackupsPage />} />
						<Route path={ROUTES.USERS} element={<UsersPage />} />
					</Route>
					<Route path={ROUTES.DIARY} element={<DiaryPage />} />
					<Route path="*" element={<NotFoundPage />} />
				</Route>
			</Route>
		</Routes>
	);
}
