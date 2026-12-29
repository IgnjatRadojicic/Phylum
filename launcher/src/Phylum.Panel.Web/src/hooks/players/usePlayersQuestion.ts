import { useSearchParams } from 'react-router';
import { PLAYERS_TABS, type PlayersTab } from '../../constants/players';
import type { PlayersQuestion, PlayerSort } from '../../models/players/PlayersDto';

const SORTS: PlayerSort[] = ['LastSeen', 'Name', 'Level', 'Played', 'Online'];

/** What the list shows is in the page's address, so that it is still there after a look at one player. */
export function usePlayersQuestion() {
	const [params, setParams] = useSearchParams();
	const tab: PlayersTab = PLAYERS_TABS.find(({ id }) => id === params.get('show'))?.id ?? 'All';
	const sort = SORTS.find(one => one === params.get('sort')) ?? 'LastSeen';
	const question: PlayersQuestion = {
		search: params.get('search') ?? '',
		filter: tab === 'Waiting' ? 'All' : tab,
		sort,
		isDescending: params.get('order') !== 'up',
		page: Math.max(0, Math.floor(Number(params.get('page')) || 0)),
	};

	/** Whatever changes, the first page is the one to look at, unless it is the page itself. */
	function change(changes: Record<string, string>) {
		setParams(before => {
			const next = new URLSearchParams(before);
			next.delete('page');
			for (const [name, value] of Object.entries(changes)) {
				if (value) next.set(name, value);
				else next.delete(name);
			}
			return next;
		}, { replace: true });
	}

	return {
		tab,
		question,
		showTab: (id: string) => change({ show: id === 'All' ? '' : id }),
		searchFor: (search: string) => change({ search }),
		goToPage: (page: number) => change({ page: page ? String(page) : '' }),
		/** A second click turns the order around. Names begin with A, numbers with the largest. */
		sortBy: (by: PlayerSort) => change({ sort: by, order: (by === sort ? question.isDescending : by === 'Name') ? 'up' : '' }),
	};
}
