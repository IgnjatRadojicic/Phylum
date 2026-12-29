import { useState } from 'react';
import { useNavigate } from 'react-router';
import BackupTable from '../../components/backups/BackupTable';
import PageTitle from '../../components/layout/PageTitle';
import Button from '../../components/ui/Button';
import ConfirmDialog from '../../components/ui/ConfirmDialog';
import Notice from '../../components/ui/Notice';
import { ROUTES } from '../../constants/routes';
import { useBackups } from '../../hooks/backups/useBackups';
import type { BackupDto } from '../../models/backups/BackupsDto';
import { formatDateTime } from '../../utils/format';

export default function BackupsPage() {
	const { backups, error, makeBackup, goBackTo, isPending } = useBackups();
	const [chosen, setChosen] = useState<BackupDto | null>(null);
	const navigate = useNavigate();

	function goBack() {
		if (chosen) goBackTo(chosen.name, { onSuccess: () => navigate(ROUTES.OVERVIEW) });
		setChosen(null);
	}

	return (
		<>
			<PageTitle title="Backups" subtitle={backups && `One every ${backups.everyHours} hours, and the last ${backups.kept} are kept.`}>
				<Button disabled={!backups || backups.isBusy || isPending} onClick={() => makeBackup()}>{backups?.isBusy ? 'Making a backup' : 'Make one now'}</Button>
			</PageTitle>
			<Notice message={error?.message} />
			{backups?.last && <Notice message={backups.last.problem && `Going back to ${backups.last.name} did not work on ${formatDateTime(backups.last.at)}, and nothing was changed: ${backups.last.problem}`} />}
			{backups?.last && !backups.last.problem && <p className="mb-4 text-quiet">On {formatDateTime(backups.last.at)} the server went back to {backups.last.name}.{backups.last.aside && ` All that was there before is also in data/${backups.last.aside}, until you delete that folder.`}</p>}
			{backups && <BackupTable backups={backups.packs} canGoBack={backups.canGoBack} isPending={isPending || backups.isBusy} onGoBack={setChosen} />}
			<p className="mt-4 text-quiet">
				All accounts, bans and progress are in a backup, but not the settings. They are on the same disk as the server, in data/backups, so copy them elsewhere now and then.
				{backups && !backups.canGoBack && ' Your accounts are in PostgreSQL and not in here, so going back has to be done by hand, together with a backup of that database.'}
			</p>
			{chosen && (
				<ConfirmDialog title="Go back to this backup?" confirmLabel="Go back" confirmVariant="danger" cancelLabel="Cancel" onConfirm={goBack} onCancel={() => setChosen(null)}>
					Everybody is sent home and the server restarts. Accounts, bans and the progress of all players are then as they were on {formatDateTime(chosen.at)}. A backup of how it is now is made first, so you can undo this.
				</ConfirmDialog>
			)}
		</>
	);
}
