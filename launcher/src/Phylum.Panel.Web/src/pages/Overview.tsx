import { useMutation, useQuery, useQueryClient } from '@tanstack/react-query';
import { useState } from 'react';
import { diaryQuery, hourQuery, send, serverQuery, type Act, type Server, type Service } from '../api';
import { Ask, Box, Button, Note, Title } from '../ui';
import { Chart } from './Chart';
import { Log } from './Log';

const nameOf = (service: string) => service === 'door' ? 'Door' : 'Fleet ' + service.slice(6);
const megabytes = (bytes: number) => Math.round(bytes / 1048576);
const doingWords: Record<Act, string> = { Start: 'Starting', Stop: 'Stopping. Everybody gets their progress first', Restart: 'Restarting. Everybody gets their progress first' };

function since(time: string) {
	const minutes = Math.max(0, Math.floor((Date.now() - Date.parse(time)) / 60000));
	if (minutes < 60) return `${minutes} min`;
	return minutes < 2880 ? `${Math.floor(minutes / 60)} h ${minutes % 60} min` : `${Math.floor(minutes / 1440)} days`;
}

function stateOf(server: Server | undefined, error: Error | null) {
	if (error) return error.message;
	if (!server) return 'Asking how it is';
	if (server.doing) return doingWords[server.doing];
	const door = server.services.find(one => one.name === 'door');
	return door?.isRunning && door.since ? `On for ${since(door.since)}` : 'Off';
}

export function Overview() {
	const client = useQueryClient(), server = useQuery(serverQuery), hour = useQuery(hourQuery);
	const [asking, setAsking] = useState<'Stop' | 'Restart' | null>(null);
	const [chosen, setChosen] = useState('door');
	const order = useMutation({
		mutationFn: (act: Act) => send(`/server/${act}`),
		onSettled: () => Promise.all([client.invalidateQueries(serverQuery), client.invalidateQueries(diaryQuery)]),
	});
	const services = server.data?.services ?? [], running = services.filter(one => one.isRunning).length;
	const isBusy = !server.data || server.isError || !!server.data.doing || order.isPending;
	const problem = order.error?.message ?? server.data?.problem;
	return (
		<>
			<div className="mb-[22px] flex flex-wrap items-center gap-3">
				<Title about={<span id="state">{stateOf(server.data, server.error)}</span>}>Your server</Title>
				<div className="flex flex-wrap gap-3">
					<Button look="primary" disabled={isBusy || running === services.length} onClick={() => order.mutate('Start')}>Start</Button>
					<Button disabled={isBusy || !running} onClick={() => setAsking('Restart')}>Restart</Button>
					<Button look="stop" disabled={isBusy || !running} onClick={() => setAsking('Stop')}>Stop</Button>
				</div>
			</div>
			{problem && <Note>{problem}</Note>}

			<div className="grid gap-4 min-[900px]:grid-cols-[minmax(0,1fr)_280px]">
				<Box className="flex h-[520px] flex-col overflow-hidden">
					<div role="tablist" className="flex gap-0.5 border-b border-line px-2">
						{services.map(({ name }) => (
							<button key={name} type="button" role="tab" aria-selected={name === chosen} onClick={() => setChosen(name)}
								className="h-[42px] border-b-2 border-transparent px-3 text-sm font-semibold text-quiet aria-selected:border-accent aria-selected:text-ink">{nameOf(name)}</button>
						))}
					</div>
					<Log key={chosen} service={chosen} />
				</Box>
				<div id="values" className="grid content-start gap-2.5">{services.map(one => <Value key={one.name} {...one} />)}</div>
			</div>
			<div className="mt-4 grid gap-4 min-[900px]:grid-cols-2">
				<Chart title="Processor" unit=" %" moments={hour.data} pick="processor" />
				<Chart title="Memory" unit=" MB" moments={hour.data} pick="memory" />
			</div>

			{asking === 'Stop' && (
				<Ask title="Stop the server?" yes={<Button type="submit" look="stop">Stop</Button>} onYes={() => order.mutate('Stop')} onClose={() => setAsking(null)}>
					Everybody is sent home with their progress. That can take a minute. Nobody can join until you start it again, and after a restart of the computer it stays off as well.
				</Ask>
			)}
			{asking === 'Restart' && (
				<Ask title="Restart the server?" yes={<Button type="submit" look="primary">Restart</Button>} onYes={() => order.mutate('Restart')} onClose={() => setAsking(null)}>
					Everybody is sent home with their progress, and can join again a minute later.
				</Ask>
			)}
		</>
	);
}

const Value = ({ name, isRunning, memory, memoryLimit, processor }: Service) => (
	<Box className="px-3.5 py-2.5">
		<div className="text-[13px] text-quiet">{nameOf(name)}</div>
		{isRunning
			? <div className="text-lg font-semibold">{megabytes(memory)} MB <span className="text-sm font-normal text-quiet">of {megabytes(memoryLimit)}, processor {processor.toFixed(0)} %</span></div>
			: <div className="text-lg font-semibold">Off</div>}
	</Box>
);
