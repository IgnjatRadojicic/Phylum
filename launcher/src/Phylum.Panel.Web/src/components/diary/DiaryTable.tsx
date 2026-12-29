import type { DiaryEntryDto } from '../../models/diary/DiaryEntryDto';
import { formatDateTime } from '../../utils/format';
import DataTable, { type Column } from '../ui/DataTable';

const COLUMNS: Column<DiaryEntryDto>[] = [
	{ header: 'When', render: entry => formatDateTime(entry.at) },
	{ header: 'Who', render: entry => <b className="font-semibold">{entry.who}</b> },
	{ header: 'What', render: entry => entry.what },
];

export default function DiaryTable({ entries }: { entries: DiaryEntryDto[] }) {
	return <DataTable columns={COLUMNS} rows={entries} rowKey={entry => entry.id} />;
}
