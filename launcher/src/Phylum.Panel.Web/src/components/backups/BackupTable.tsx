import type { BackupDto } from '../../models/backups/BackupsDto';
import { formatDateTime, formatSize } from '../../utils/format';
import DataTable, { type Column } from '../ui/DataTable';
import TextButton from '../ui/TextButton';

interface BackupTableProps {
	backups: BackupDto[];
	canGoBack: boolean;
	isPending: boolean;
	onGoBack: (backup: BackupDto) => void;
}

export default function BackupTable({ backups, canGoBack, isPending, onGoBack }: BackupTableProps) {
	const columns: Column<BackupDto>[] = [
		{ header: 'Made', render: one => <b className="font-semibold whitespace-nowrap">{formatDateTime(one.at)}</b> },
		{ header: 'Players', render: one => one.players ?? <span className="text-danger">Damaged</span> },
		{ header: 'Size', render: one => <span className="whitespace-nowrap">{formatSize(one.bytes)}</span> },
		{ header: 'File', render: one => <code className="font-mono text-[13px] whitespace-nowrap">{one.name}</code> },
		{ header: '', render: one => canGoBack && one.players !== null && <div className="text-right"><TextButton disabled={isPending} onClick={() => onGoBack(one)}>Go back to this</TextButton></div> },
	];
	return <DataTable columns={columns} rows={backups} rowKey={one => one.name} empty="There is no backup yet." />;
}
