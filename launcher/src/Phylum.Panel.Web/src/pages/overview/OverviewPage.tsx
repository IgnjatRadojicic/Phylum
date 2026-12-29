import PageTitle from '../../components/layout/PageTitle';
import LogPanel from '../../components/server/LogPanel';
import ServerControls from '../../components/server/ServerControls';
import ServerState from '../../components/server/ServerState';
import ServiceList from '../../components/server/ServiceList';
import UsageCharts from '../../components/server/UsageCharts';
import Notice from '../../components/ui/Notice';
import { useServerAction } from '../../hooks/server/useServerAction';
import { useServerStatus } from '../../hooks/server/useServerStatus';

export default function OverviewPage() {
	const { data: status } = useServerStatus();
	const { mutate: runAction, isPending, error } = useServerAction();
	return (
		<>
			<PageTitle title="Your server" subtitle={<span id="state"><ServerState /></span>}>
				<ServerControls onAction={runAction} isPending={isPending} />
			</PageTitle>
			<Notice message={error?.message ?? status?.problem} />
			<div className="grid gap-4 min-[900px]:grid-cols-[minmax(0,1fr)_280px]">
				<LogPanel />
				<ServiceList />
			</div>
			<UsageCharts />
		</>
	);
}
