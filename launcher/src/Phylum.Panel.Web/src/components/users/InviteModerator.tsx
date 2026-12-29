import { UsersAPIService } from '../../api_services/users/UsersAPIService';
import { ROUTES } from '../../constants/routes';
import { VALIDATION } from '../../constants/validation';
import { useUsersMutation } from '../../hooks/users/useUsersMutation';
import Button from '../ui/Button';
import CopyButton from '../ui/CopyButton';
import Form from '../ui/Form';
import FormError from '../ui/FormError';
import Panel from '../ui/Panel';
import PanelTitle from '../ui/PanelTitle';
import TextField from '../ui/TextField';

export default function InviteModerator() {
	const { mutate: invite, data: invitation, isPending, error } = useUsersMutation(({ note }: { note: string }) => UsersAPIService.invite(note));
	const link = invitation && `${invitation.origin ?? location.origin}${ROUTES.JOIN}#${invitation.code}`;
	return (
		<Panel>
			<PanelTitle>New moderator</PanelTitle>
			<div className="grid gap-4 p-4">
				<p className="text-quiet">Moderators start and stop the server, look after the players and give commands. They cannot see the logs, the settings or the backups, and not who may sign in.</p>
				<Form onSubmit={invite} className="flex flex-wrap items-end gap-3">
					<div className="min-w-60 flex-1"><TextField label="Whom is it for?" name="note" maxLength={VALIDATION.NOTE_MAX} autoComplete="off" /></div>
					<Button type="submit" variant="primary" disabled={isPending}>Make a link</Button>
				</Form>
				<FormError error={error} />
				{link && (
					<div className="grid gap-2">
						<div className="flex flex-wrap items-center gap-3">
							<code data-link className="min-w-60 flex-1 rounded border border-edge bg-deep px-3.5 py-2.5 font-mono text-[13px] wrap-anywhere">{link}</code>
							<CopyButton key={link} text={link} />
						</div>
						<p className="text-sm text-quiet">
							It is shown only now, works once and for 24 hours. Send it to nobody else: whoever has it can become a moderator.
							{!invitation.origin && ' It leads to the same address that you use, so the moderator needs a way to this server first. The guide for hosts tells how.'}
						</p>
					</div>
				)}
			</div>
		</Panel>
	);
}
