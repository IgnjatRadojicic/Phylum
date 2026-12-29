import { Route, Routes } from 'react-router';
import AppLayout from './components/layout/AppLayout';
import AuthLayout from './components/layout/AuthLayout';
import ProtectedRoute from './components/protected_route/ProtectedRoute';
import { ROUTES } from './constants/routes';
import EmergencyCodesPage from './pages/auth/EmergencyCodesPage';
import SetupPage from './pages/auth/SetupPage';
import SignInCodePage from './pages/auth/SignInCodePage';
import SignInPage from './pages/auth/SignInPage';
import DiaryPage from './pages/diary/DiaryPage';
import NotFoundPage from './pages/not_found/NotFoundPage';
import OverviewPage from './pages/overview/OverviewPage';

export default function App() {
	return (
		<Routes>
			<Route element={<AuthLayout />}>
				<Route element={<ProtectedRoute stage="setup" />}><Route path={ROUTES.SETUP} element={<SetupPage />} /></Route>
				<Route element={<ProtectedRoute stage="codes" />}><Route path={ROUTES.EMERGENCY_CODES} element={<EmergencyCodesPage />} /></Route>
				<Route element={<ProtectedRoute stage="signin" />}><Route path={ROUTES.SIGN_IN} element={<SignInPage />} /></Route>
				<Route element={<ProtectedRoute stage="code" />}><Route path={ROUTES.SIGN_IN_CODE} element={<SignInCodePage />} /></Route>
			</Route>

			<Route element={<ProtectedRoute stage="in" />}>
				<Route element={<AppLayout />}>
					<Route path={ROUTES.OVERVIEW} element={<OverviewPage />} />
					<Route path={ROUTES.DIARY} element={<DiaryPage />} />
					<Route path="*" element={<NotFoundPage />} />
				</Route>
			</Route>
		</Routes>
	);
}
