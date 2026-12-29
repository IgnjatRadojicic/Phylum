import { Outlet } from 'react-router';
import Header from './Header';

/** Around every page on the way in. */
export default function AuthLayout() {
	return (
		<>
			<Header />
			<main className="mx-auto max-w-[460px] px-6 pt-12 pb-16"><Outlet /></main>
		</>
	);
}
