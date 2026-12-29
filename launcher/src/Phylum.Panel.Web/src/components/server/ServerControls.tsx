import { useState } from 'react';
import { useServerStatus } from '../../hooks/server/useServerStatus';
import type { ServerAction } from '../../models/server/ServerStatusDto';
import Button from '../ui/Button';
import ServerActionDialog, { type RiskyAction } from './ServerActionDialog';

interface ServerControlsProps {
	onAction: (action: ServerAction) => void;
	isPending: boolean;
}

export default function ServerControls({ onAction, isPending }: ServerControlsProps) {
	const { data: status, isError } = useServerStatus();
	const [asking, setAsking] = useState<RiskyAction | null>(null);

	const services = status?.services ?? [], running = services.filter(service => service.isRunning).length;
	const isBusy = !status || isError || status.doing !== null || isPending;

	function confirm() {
		if (asking) onAction(asking);
		setAsking(null);
	}

	return (
		<div className="flex flex-wrap gap-3">
			<Button variant="primary" disabled={isBusy || running === services.length} onClick={() => onAction('Start')}>Start</Button>
			<Button disabled={isBusy || running === 0} onClick={() => setAsking('Restart')}>Restart</Button>
			<Button variant="danger" disabled={isBusy || running === 0} onClick={() => setAsking('Stop')}>Stop</Button>
			{asking && <ServerActionDialog action={asking} onConfirm={confirm} onCancel={() => setAsking(null)} />}
		</div>
	);
}
