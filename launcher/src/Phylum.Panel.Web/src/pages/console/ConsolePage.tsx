import { useRef, useState } from 'react';
import CommandHistory from '../../components/console/CommandHistory';
import CommandInput from '../../components/console/CommandInput';
import CommandList from '../../components/console/CommandList';
import PageTitle from '../../components/layout/PageTitle';
import Panel from '../../components/ui/Panel';
import type { Command } from '../../constants/commands';
import { useCommands } from '../../hooks/server/useCommands';

export default function ConsolePage() {
	const { records, runCommand, isPending } = useCommands();
	const [command, setCommand] = useState('');
	const input = useRef<HTMLInputElement>(null);

	function choose({ name, needs }: Command) {
		setCommand(needs ? `${name} ` : name);
		input.current?.focus();
	}

	function run(typed: string) {
		runCommand(typed);
		setCommand('');
	}

	return (
		<>
			<PageTitle title="Console" subtitle="Every command is written into the diary." />
			<div className="grid gap-4 min-[900px]:grid-cols-[minmax(0,1fr)_380px]">
				<Panel className="flex h-[600px] flex-col overflow-hidden">
					<CommandHistory records={records} />
					<CommandInput inputRef={input} value={command} onChange={setCommand} onRun={run} isPending={isPending} earlier={records.map(record => record.command)} />
				</Panel>
				<CommandList onChoose={choose} />
			</div>
		</>
	);
}
