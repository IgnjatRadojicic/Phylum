import { useServerUsage } from '../../hooks/server/useServerUsage';
import LineChart from '../ui/LineChart';

export default function UsageCharts() {
	const { data: usage = [], dataUpdatedAt } = useServerUsage();
	return (
		<div className="mt-4 grid gap-4 min-[900px]:grid-cols-2">
			<LineChart title="Processor" unit=" %" until={dataUpdatedAt} points={usage.map(({ at, processor }) => ({ at, value: processor }))} />
			<LineChart title="Memory" unit=" MB" until={dataUpdatedAt} points={usage.map(({ at, memory }) => ({ at, value: memory }))} />
		</div>
	);
}
