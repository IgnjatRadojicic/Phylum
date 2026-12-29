import { CHANGE_LABELS } from '../../constants/players';
import type { ChangeDto } from '../../models/players/PlayersDto';
import { formatDateTime } from '../../utils/format';
import DataTable, { type Column } from '../ui/DataTable';
import TextButton from '../ui/TextButton';

interface WaitingChangesProps {
	changes: ChangeDto[];
	/** Null: only an admin can. */
	onWithdraw: ((change: ChangeDto) => void) | null;
}

/** What an admin wanted to give or take, and that did not happen (yet). What is done stands in the history. */
export default function WaitingChanges({ changes, onWithdraw }: WaitingChangesProps) {
	const open = changes.filter(change => change.state === 'Waiting' || change.state === 'Refused');
	const columns: Column<ChangeDto>[] = [
		{ header: 'What', render: change => <b className="font-semibold">{CHANGE_LABELS[change.kind]} {change.name}</b> },
		{ header: 'By', render: change => change.by },
		{ header: 'When', render: change => <span className="whitespace-nowrap">{formatDateTime(change.askedAt)}</span> },
		{ header: 'How it stands', render: change => change.state === 'Waiting' ? 'Waits until they sign in, or their level is over' : <span className="text-warning">{change.problem}</span> },
		{ header: '', render: change => <div className="text-right">{change.state === 'Waiting' && onWithdraw && <TextButton onClick={() => onWithdraw(change)}>Withdraw</TextButton>}</div> },
	];
	return open.length > 0 ? <DataTable columns={columns} rows={open} rowKey={change => String(change.id)} empty="" /> : null;
}
