import type { ServiceStatusDto } from '../../models/server/ServerStatusDto';
import { formatService, toMegabytes } from '../../utils/format';
import Panel from '../ui/Panel';

export default function ServiceCard({ name, isRunning, memory, memoryLimit, processor }: ServiceStatusDto) {
	return (
		<Panel className="px-3.5 py-2.5">
			<div className="text-[13px] text-quiet">{formatService(name)}</div>
			<div className="text-lg font-semibold">
				{isRunning ? <>{toMegabytes(memory)} MB <span className="text-sm font-normal text-quiet">of {toMegabytes(memoryLimit)}, processor {processor.toFixed(0)} %</span></> : 'Off'}
			</div>
		</Panel>
	);
}
