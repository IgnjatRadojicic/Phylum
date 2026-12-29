import { useState } from 'react';
import { Link, useParams } from 'react-router';
import PageTitle from '../../components/layout/PageTitle';
import EarlierSaves from '../../components/players/EarlierSaves';
import PlayerBelongings from '../../components/players/PlayerBelongings';
import PlayerActions from '../../components/players/PlayerActions';
import PlayerHistory from '../../components/players/PlayerHistory';
import PlayerNumbers from '../../components/players/PlayerNumbers';
import PlayerVisits from '../../components/players/PlayerVisits';
import Notice from '../../components/ui/Notice';
import Tabs from '../../components/ui/Tabs';
import { ROUTES } from '../../constants/routes';
import { usePlayer } from '../../hooks/players/usePlayer';
import { describePlayer } from '../../utils/players';

const TABS = [{ id: 'numbers', label: 'Numbers' }, { id: 'heroes', label: 'Heroes' }, { id: 'items', label: 'Items' }, { id: 'history', label: 'History' }, { id: 'visits', label: 'Visits' }, { id: 'earlier', label: 'Earlier progress' }];

export default function PlayerPage() {
	const { name = '' } = useParams();
	const { data: page, error } = usePlayer(name);
	const [tab, setTab] = useState('numbers');
	const player = page?.player;
	return (
		<>
			<PageTitle title={player?.name ?? name} subtitle={player && [player.fleet === null ? 'Not here right now' : player.fleet ? `Plays in ${player.fleet} right now` : 'Plays right now', describePlayer(player, page.isWhitelist)].filter(Boolean).join('. ')}>
				<Link to={ROUTES.PLAYERS} className="font-semibold text-accent-text hover:text-[#b4cc80]">All players</Link>
			</PageTitle>
			<Notice message={error?.message} />
			{page && (
				<>
					<PlayerActions player={page.player} isWhitelist={page.isWhitelist} />
					<div className="mb-4"><Tabs tabs={TABS.filter(({ id }) => id !== 'visits' || page.visits)} activeId={tab} onSelect={setTab} /></div>
					{tab === 'numbers' && <PlayerNumbers page={page} />}
					{(tab === 'heroes' || tab === 'items') && <PlayerBelongings key={tab} name={page.player.name} kind={tab} />}
					{tab === 'history' && <PlayerHistory name={page.player.name} history={page.history} />}
					{tab === 'visits' && page.visits && <PlayerVisits visits={page.visits} />}
					{tab === 'earlier' && <EarlierSaves name={page.player.name} />}
				</>
			)}
		</>
	);
}
