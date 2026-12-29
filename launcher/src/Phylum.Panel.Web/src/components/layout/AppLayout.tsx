import { Outlet } from 'react-router';
import Header from './Header';
import NavBar from './NavBar';
import UserMenu from './UserMenu';

/** Around every page for somebody who is signed in. */
export default function AppLayout() {
	return (
		<>
			<Header><UserMenu /></Header>
			<NavBar />
			<main className="mx-auto max-w-[1280px] px-6 pt-7 pb-16"><Outlet /></main>
		</>
	);
}
