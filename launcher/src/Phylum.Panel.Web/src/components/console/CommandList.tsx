import { COMMANDS, type Command } from '../../constants/commands';
import Panel from '../ui/Panel';
import PanelTitle from '../ui/PanelTitle';

/** A click only writes the command down. It runs when somebody sends it. */
export default function CommandList({ onChoose }: { onChoose: (command: Command) => void }) {
	return (
		<Panel className="flex h-[600px] flex-col overflow-hidden">
			<PanelTitle>Commands</PanelTitle>
			<ul className="flex-1 divide-y divide-line overflow-auto">
				{COMMANDS.map(command => (
					<li key={command.name}>
						<button type="button" onClick={() => onChoose(command)} className="w-full px-4 py-2 text-left -outline-offset-2 hover:bg-button">
							<code className="font-mono text-[13px]">{command.name} <span className="text-faint">{command.needs}</span></code>
							<span className="block text-[13px] text-quiet">{command.does}</span>
						</button>
					</li>
				))}
			</ul>
		</Panel>
	);
}
