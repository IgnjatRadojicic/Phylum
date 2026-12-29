import { UsersAPIService } from '../../api_services/users/UsersAPIService';
import PageTitle from '../../components/layout/PageTitle';
import Notice from '../../components/ui/Notice';
import InvitationTable from '../../components/users/InvitationTable';
import InviteModerator from '../../components/users/InviteModerator';
import UserTable from '../../components/users/UserTable';
import { useUsers } from '../../hooks/users/useUsers';
import { useUsersMutation } from '../../hooks/users/useUsersMutation';

export default function UsersPage() {
	const { data, error } = useUsers();
	const removal = useUsersMutation(UsersAPIService.removeUser);
	const takingBack = useUsersMutation(UsersAPIService.takeBackInvitation);
	return (
		<>
			<PageTitle title="Users" subtitle="Who may sign in here. Players do not need an account for this page." />
			<Notice message={(removal.error ?? takingBack.error ?? error)?.message} />
			<div className="grid gap-6">
				<UserTable users={data?.users ?? []} onRemove={removal.mutate} />
				<InviteModerator />
				{data && data.invitations.length > 0 && (
					<div>
						<h2 className="mb-2.5 font-semibold">Links that nobody has used yet</h2>
						<InvitationTable invitations={data.invitations} onTakeBack={takingBack.mutate} />
					</div>
				)}
			</div>
		</>
	);
}
