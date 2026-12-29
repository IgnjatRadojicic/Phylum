import { useSyncExternalStore } from 'react';

// Which page the address bar names. A few lines are enough as long as no address has anything variable in it
const listen = (changed: () => void) => {
	addEventListener('popstate', changed);
	return () => removeEventListener('popstate', changed);
};

export const usePlace = () => useSyncExternalStore(listen, () => location.pathname);

export function go(to: string) {
	if (to !== location.pathname) history.pushState(null, '', to);
	dispatchEvent(new PopStateEvent('popstate'));
}
