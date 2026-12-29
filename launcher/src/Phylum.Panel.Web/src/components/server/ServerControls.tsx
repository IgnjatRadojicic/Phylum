import { useState } from 'react';
import { useServerStatus } from '../../hooks/server/useServerStatus';
import type { ServerAction } from '../../models/server/ServerStatusDto';
import Button from '../ui/Button';
import ConfirmDialog from '../ui/ConfirmDialog';

const CONFIRMATIONS = {
	Stop: {
		title: 'Stop the server?',
		variant: 'danger',
		text: 'Everybody is sent home with their progress. That can take a minute. Nobody can join until you start it again, and after a restart of the computer it stays off as well.',
	},
	Restart: {
		title: 'Restart the server?',
		variant: 'primary',
		text: 'Everybody is sent home with their progress, and can join again a minute later.',
	},
} as const;

interface ServerControlsProps {
	onAction: (action: ServerAction) => void;
	isPending: boolean;
}

export default function ServerControls({ onAction, isPending }: ServerControlsProps) {
	const { data: status, isError } = useServerStatus();
	const [asking, setAsking] = useState<keyof typeof CONFIRMATIONS | null>(null);

	const services = status?.services ?? [], running = services.filter(service => service.isRunning).length;
	const isBusy = !status || isError || status.doing !== null || isPending;
	const question = asking && CONFIRMATIONS[asking];

	function confirm() {
		if (asking) onAction(asking);
		setAsking(null);
	}

	return (
		<div className="flex flex-wrap gap-3">
			<Button variant="primary" disabled={isBusy || running === services.length} onClick={() => onAction('Start')}>Start</Button>
			<Button disabled={isBusy || running === 0} onClick={() => setAsking('Restart')}>Restart</Button>
			<Button variant="danger" disabled={isBusy || running === 0} onClick={() => setAsking('Stop')}>Stop</Button>
			{question && (
				<ConfirmDialog title={question.title} confirmLabel={asking} confirmVariant={question.variant} cancelLabel="Leave it on" onConfirm={confirm} onCancel={() => setAsking(null)}>
					{question.text}
				</ConfirmDialog>
			)}
		</div>
	);
}
