import { useState } from 'react';
import type { UserDto } from '../../models/users/UsersDto';
import { formatDateTime } from '../../utils/format';
import ConfirmDialog from '../ui/ConfirmDialog';
import DataTable, { type Column } from '../ui/DataTable';
import TextButton from '../ui/TextButton';

interface UserTableProps {
	users: UserDto[];
	onRemove: (name: string) => void;
}

export default function UserTable({ users, onRemove }: UserTableProps) {
	const [removing, setRemoving] = useState<string | null>(null);
	const columns: Column<UserDto>[] = [
		{ header: 'Name', render: user => <b className="font-semibold">{user.name}</b> },
		{ header: 'Role', render: user => user.role },
		{ header: 'Last signed in', render: user => user.lastSignInAt ? formatDateTime(user.lastSignInAt) : 'Never' },
		{ header: '', render: user => user.role === 'Moderator' && <div className="text-right"><TextButton onClick={() => setRemoving(user.name)}>Remove</TextButton></div> },
	];

	function confirm() {
		if (removing) onRemove(removing);
		setRemoving(null);
	}

	return (
		<>
			<DataTable columns={columns} rows={users} rowKey={user => user.name} />
			{removing && (
				<ConfirmDialog title={`Remove ${removing}?`} confirmLabel="Remove" confirmVariant="danger" cancelLabel="Keep" onConfirm={confirm} onCancel={() => setRemoving(null)}>
					They are signed out at once and cannot come back without a new link. What they did stays in the diary.
				</ConfirmDialog>
			)}
		</>
	);
}
