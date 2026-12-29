import type { PlayerDto } from '../../models/players/PlayersDto';
import { formatDateTime } from '../../utils/format';
import { describePlayer } from '../../utils/players';
import DataTable, { type Column } from '../ui/DataTable';
import TextButton from '../ui/TextButton';

interface PlayerTableProps {
	players: PlayerDto[];
	isWhitelist: boolean;
	onChoose: (name: string) => void;
}

export default function PlayerTable({ players, isWhitelist, onChoose }: PlayerTableProps) {
	const columns: Column<PlayerDto>[] = [
		{ header: 'Name', render: player => <b className="font-semibold">{player.name}</b> },
		{ header: 'Where', render: player => player.fleet === null ? <span className="text-quiet">Away</span> : player.fleet || 'Here' },
		{ header: 'Last here', render: player => formatDateTime(player.lastSeenAt) },
		{ header: 'Note', render: player => <span className={player.isBanned ? 'text-danger' : 'text-quiet'}>{describePlayer(player, isWhitelist)}</span> },
		{ header: '', render: player => <div className="text-right"><TextButton onClick={() => onChoose(player.name)}>Manage</TextButton></div> },
	];
	return <DataTable columns={columns} rows={players} rowKey={player => player.name} />;
}
