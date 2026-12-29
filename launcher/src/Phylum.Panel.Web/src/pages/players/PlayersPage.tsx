import { useState } from 'react';
import PageTitle from '../../components/layout/PageTitle';
import PlayerDialog from '../../components/players/PlayerDialog';
import PlayerTable from '../../components/players/PlayerTable';
import WaitingTable from '../../components/players/WaitingTable';
import Notice from '../../components/ui/Notice';
import TextField from '../../components/ui/TextField';
import { usePlayerCommand } from '../../hooks/players/usePlayerCommand';
import { usePlayers } from '../../hooks/players/usePlayers';

export default function PlayersPage() {
	const { data, error } = usePlayers();
	const allowing = usePlayerCommand();
	const [search, setSearch] = useState('');
	const [chosen, setChosen] = useState<string | null>(null);

	const { players = [], waiting = [], isWhitelist = true } = data ?? {};
	const found = players.filter(player => player.name.toLowerCase().includes(search.trim().toLowerCase()));
	// Those who are here first. Else as they come, which is by name
	const sorted = [...found].sort((a, b) => Number(b.fleet !== null) - Number(a.fleet !== null));
	const player = players.find(one => one.name === chosen);

	return (
		<>
			<PageTitle title="Players" subtitle={data && `${players.filter(one => one.fleet !== null).length} here now, ${players.length} have an account`} />
			<Notice message={(allowing.error ?? error)?.message} />
			{waiting.length > 0 && (
				<div className="mb-6">
					<h2 className="mb-2.5 font-semibold">Waiting to join</h2>
					<WaitingTable waiting={waiting} onAllow={number => allowing.mutate(`allow @${number}`)} />
				</div>
			)}
			<div className="mb-4 max-w-sm"><TextField label="Search" type="search" required={false} value={search} onChange={event => setSearch(event.target.value)} /></div>
			<PlayerTable players={sorted} isWhitelist={isWhitelist} onChoose={setChosen} />
			{player && <PlayerDialog key={player.name} player={player} isWhitelist={isWhitelist} onClose={() => setChosen(null)} />}
		</>
	);
}
