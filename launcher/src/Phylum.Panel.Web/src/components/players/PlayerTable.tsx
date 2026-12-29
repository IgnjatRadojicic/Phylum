import { Link } from 'react-router';
import { toPlayer } from '../../constants/routes';
import { useCatalogue } from '../../hooks/catalogue/useCatalogue';
import type { PlayerDto, PlayerSort, PlayersQuestion } from '../../models/players/PlayersDto';
import { heroPicture } from '../../utils/catalogue';
import { formatDateTime, formatHours } from '../../utils/format';
import { describePlayer } from '../../utils/players';
import DataTable, { type Column } from '../ui/DataTable';
import GamePicture from '../ui/GamePicture';

interface PlayerTableProps {
	players: PlayerDto[];
	isWhitelist: boolean;
	question: PlayersQuestion;
	onSort: (by: PlayerSort) => void;
}

export default function PlayerTable({ players, isWhitelist, question, onSort }: PlayerTableProps) {
	const { data: catalogue } = useCatalogue();
	const pictureOf = ({ hero }: PlayerDto) => { const known = hero === null ? undefined : catalogue?.heroOf.get(hero); return known && heroPicture(known.noun); };
	const columns: Column<PlayerDto, PlayerSort>[] = [
		{ header: 'Name', sortKey: 'Name', render: player => <Link to={toPlayer(player.name)} className="flex items-center gap-3 font-semibold whitespace-nowrap text-accent-text hover:text-[#b4cc80]">{catalogue && <GamePicture src={pictureOf(player)} size={36} />}{player.name}</Link> },
		{ header: 'Where', render: player => player.fleet === null ? <span className="text-quiet">Away</span> : player.fleet || 'Here' },
		{ header: 'Level', sortKey: 'Level', render: player => player.level ?? '-' },
		{ header: 'In levels', sortKey: 'Played', render: player => <span className="whitespace-nowrap">{formatHours(player.playedSeconds)}</span> },
		{ header: 'Online', sortKey: 'Online', render: player => <span className="whitespace-nowrap">{formatHours(player.onlineSeconds)}</span> },
		{ header: 'Last here', sortKey: 'LastSeen', render: player => <span className="whitespace-nowrap">{player.fleet === null ? formatDateTime(player.lastSeenAt) : 'Now'}</span> },
		{ header: 'Note', render: player => <span className={player.isBanned ? 'text-danger' : 'text-quiet'}>{describePlayer(player, isWhitelist)}</span> },
	];
	return <DataTable columns={columns} rows={players} rowKey={player => player.name} sort={{ by: question.sort, isDescending: question.isDescending, onChange: onSort }} empty="Nobody" />;
}
