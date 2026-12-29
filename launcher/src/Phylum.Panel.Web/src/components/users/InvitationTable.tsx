import type { InvitationDto } from '../../models/users/UsersDto';
import { formatDateTime } from '../../utils/format';
import DataTable, { type Column } from '../ui/DataTable';
import TextButton from '../ui/TextButton';

interface InvitationTableProps {
	invitations: InvitationDto[];
	onTakeBack: (id: number) => void;
}

export default function InvitationTable({ invitations, onTakeBack }: InvitationTableProps) {
	const columns: Column<InvitationDto>[] = [
		{ header: 'For', render: invitation => <b className="font-semibold">{invitation.note}</b> },
		{ header: 'Made by', render: invitation => invitation.madeBy },
		{ header: 'Good until', render: invitation => formatDateTime(invitation.endsAt) },
		{ header: '', render: invitation => <div className="text-right"><TextButton onClick={() => onTakeBack(invitation.id)}>Take back</TextButton></div> },
	];
	return <DataTable columns={columns} rows={invitations} rowKey={invitation => invitation.id} />;
}
