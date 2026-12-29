import { DOOR } from '../../constants/server';
import { useServerStatus } from '../../hooks/server/useServerStatus';
import { ACTION_IN_PROGRESS, formatDuration } from '../../utils/format';

/** How the server is, in one line. */
export default function ServerState() {
	const { data: status, error, dataUpdatedAt } = useServerStatus();
	if (error) return error.message;
	if (!status) return 'Asking how it is';
	if (status.doing) return ACTION_IN_PROGRESS[status.doing];
	const door = status.services.find(service => service.name === DOOR);
	return door?.isRunning && door.since ? `On for ${formatDuration(door.since, dataUpdatedAt)}` : 'Off';
}
