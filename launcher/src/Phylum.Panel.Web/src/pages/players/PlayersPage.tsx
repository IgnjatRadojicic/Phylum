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
	const [search, setSearch] = useState('');
	const { data, error } = usePlayers(search);
	const allowing = usePlayerCommand();
	const [chosen, setChosen] = useState<string | null>(null);

	const { players = [], waiting = [], isWhitelist = true } = data ?? {};
	const player = players.find(one => one.name === chosen);

	return (
		<>
			<PageTitle title="Players" subtitle={data && `${data.here} here now, ${data.total} have an account`} />
			<Notice message={(allowing.error ?? error)?.message} />
			{waiting.length > 0 && (
				<div className="mb-6">
					<h2 className="mb-2.5 font-semibold">Waiting to join</h2>
					<WaitingTable waiting={waiting} onAllow={number => allowing.mutate(`allow @${number}`)} />
				</div>
			)}
			<div className="mb-4 max-w-sm"><TextField label="Search" type="search" required={false} value={search} onChange={event => setSearch(event.target.value)} /></div>
			<PlayerTable players={players} isWhitelist={isWhitelist} onChoose={setChosen} />
			{player && <PlayerDialog key={player.name} player={player} isWhitelist={isWhitelist} onClose={() => setChosen(null)} />}
		</>
	);
}
