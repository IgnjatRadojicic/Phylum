import type { VisitDto } from '../../models/players/PlayersDto';
import { formatDateTime, formatDuration } from '../../utils/format';
import DataTable, { type Column } from '../ui/DataTable';

const COLUMNS: Column<VisitDto>[] = [
	{ header: 'From', render: visit => formatDateTime(visit.from) },
	{ header: 'Until', render: visit => formatDateTime(visit.until) },
	{ header: 'How long', render: visit => formatDuration(visit.from, Date.parse(visit.until)) },
	{ header: 'Where', render: visit => visit.fleet },
];

export default function PlayerVisits({ visits }: { visits: VisitDto[] }) {
	return (
		<>
			<p className="mb-4 text-quiet">Only admins see this. Visits are deleted after 90 days.</p>
			<DataTable columns={COLUMNS} rows={visits} rowKey={visit => visit.from} empty="No visits are written down." />
		</>
	);
}
