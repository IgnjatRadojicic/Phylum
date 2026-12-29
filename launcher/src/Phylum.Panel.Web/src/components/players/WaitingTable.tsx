import type { WaitingDto } from '../../models/players/PlayersDto';
import { formatDateTime } from '../../utils/format';
import DataTable, { type Column } from '../ui/DataTable';
import TextButton from '../ui/TextButton';

interface WaitingTableProps {
	waiting: WaitingDto[];
	/** By their number: two who wait can have the same name. */
	onAllow: (number: number) => void;
}

export default function WaitingTable({ waiting, onAllow }: WaitingTableProps) {
	const columns: Column<WaitingDto>[] = [
		{ header: 'Name', render: one => <b className="font-semibold">{one.name}</b> },
		{ header: 'Asked', render: one => formatDateTime(one.askedAt) },
		{ header: 'Key begins with', render: one => <code className="font-mono text-[13px]">{one.keyStart}</code> },
		{ header: 'Known', render: one => one.isKnown ? 'Has an account here' : 'New' },
		{ header: '', render: one => <div className="text-right"><TextButton onClick={() => onAllow(one.number)}>Allow</TextButton></div> },
	];
	return <DataTable columns={columns} rows={waiting} rowKey={one => one.number} empty="Nobody waits." />;
}
