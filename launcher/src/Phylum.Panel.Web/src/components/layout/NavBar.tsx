import { NavLink } from 'react-router';
import { NAV_ITEMS, ROUTES } from '../../constants/routes';
import { useAuth } from '../../hooks/auth/useAuth';

export default function NavBar() {
	const { isAdmin } = useAuth();
	return (
		<nav className="border-b border-line bg-side">
			<div className="mx-auto flex max-w-[1280px] gap-1 overflow-x-auto px-6 [scrollbar-width:none]">
				{NAV_ITEMS.filter(item => isAdmin || !item.isForAdmins).map(({ label, to }) => (
					<NavLink key={to} to={to} end={to === ROUTES.OVERVIEW} className="border-b-2 border-transparent px-4 pt-3 pb-2.5 font-semibold whitespace-nowrap text-quiet hover:bg-button hover:text-ink aria-[current]:border-accent aria-[current]:text-ink">{label}</NavLink>
				))}
			</div>
		</nav>
	);
}
