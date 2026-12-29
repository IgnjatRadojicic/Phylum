import { useState } from 'react';
import { useNavigate } from 'react-router';
import { ROUTES } from '../../constants/routes';
import { useServerAction } from '../../hooks/server/useServerAction';
import ServerActionDialog from '../server/ServerActionDialog';
import Button from '../ui/Button';
import FormError from '../ui/FormError';
import Panel from '../ui/Panel';

/** The settings in the file are others than those the server runs with. */
export default function RestartNotice() {
	const navigate = useNavigate();
	const { mutate: runAction, isPending, error } = useServerAction();
	const [isAsking, setIsAsking] = useState(false);

	function restart() {
		setIsAsking(false);
		runAction('Restart', { onSuccess: () => navigate(ROUTES.OVERVIEW) });
	}

	return (
		<Panel className="mb-4 flex flex-wrap items-center gap-3 px-4 py-3">
			<div className="mr-auto"><b className="font-semibold">Saved, but not in use yet.</b> <span className="text-quiet">Changed settings count after a restart.</span><FormError error={error} /></div>
			<Button disabled={isPending} onClick={() => setIsAsking(true)}>Restart now</Button>
			{isAsking && <ServerActionDialog action="Restart" onConfirm={restart} onCancel={() => setIsAsking(false)} />}
		</Panel>
	);
}
