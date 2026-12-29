import { useState } from 'react';
import { DOOR } from '../../constants/server';
import { useServerStatus } from '../../hooks/server/useServerStatus';
import { formatService } from '../../utils/format';
import Panel from '../ui/Panel';
import Tabs from '../ui/Tabs';
import LogView from './LogView';

/** The logs of the door and the fleets, one at a time. */
export default function LogPanel() {
	const { data: status } = useServerStatus();
	const [service, setService] = useState(DOOR);
	const tabs = status?.services.map(({ name }) => ({ id: name, label: formatService(name) })) ?? [];
	return (
		<Panel className="flex h-[520px] flex-col overflow-hidden">
			<Tabs tabs={tabs} activeId={service} onSelect={setService} />
			<LogView key={service} service={service} />
		</Panel>
	);
}
