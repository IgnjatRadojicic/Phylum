import { useStickToBottom } from '../../hooks/other/useStickToBottom';
import type { CommandRecord } from '../../hooks/server/useCommands';

export default function CommandHistory({ records }: { records: CommandRecord[] }) {
	const { ref, onScroll } = useStickToBottom<HTMLDivElement>(records);
	return (
		<div ref={ref} onScroll={onScroll} tabIndex={0} role="log" aria-label="Commands and answers"
			className="flex-1 overflow-auto bg-deep px-4 py-3.5 font-mono text-[13px] leading-[1.65] wrap-anywhere whitespace-pre-wrap text-[#c9d6dd]">
			{records.length === 0 && <span className="text-faint">What the server answers comes here.</span>}
			{records.map(({ id, command, answer, isError }) => (
				<div key={id} className="mb-2.5">
					<div className="text-accent-text">&gt; {command}</div>
					<div className={isError ? 'text-warning' : undefined}>{answer}</div>
				</div>
			))}
		</div>
	);
}
