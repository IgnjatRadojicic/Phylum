import { useStickToBottom } from '../../hooks/other/useStickToBottom';
import { useServiceLog } from '../../hooks/server/useServiceLog';
import LogLine from './LogLine';

export default function LogView({ service }: { service: string }) {
	const { data: log } = useServiceLog(service);
	const { ref, onScroll } = useStickToBottom<HTMLDivElement>(log);
	return (
		<div ref={ref} onScroll={onScroll} tabIndex={0} role="log" aria-label="The log"
			className="flex-1 overflow-auto bg-deep px-4 py-3.5 font-mono text-[13px] leading-[1.65] wrap-anywhere whitespace-pre-wrap text-[#c9d6dd]">
			{log?.lines.map(line => <LogLine key={line.id} at={line.at} text={line.text} />)}
		</div>
	);
}
