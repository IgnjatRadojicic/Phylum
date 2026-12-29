import { useQuery, useQueryClient } from '@tanstack/react-query';
import { memo, useLayoutEffect, useRef } from 'react';
import { logQuery, type LogLine } from '../api';

const clock = (time: string) => new Date(time).toLocaleTimeString([], { hour12: false });

// React puts all of it in as text, never as HTML: a log can have anything in it
const Line = memo(({ line }: { line: LogLine }) => {
	const [, level, text] = /^(?:\d\d:\d\d:\d\d )?(?:(info|warn|fail|crit): [\w.]+\[\d+\] ?)?(.*)$/.exec(line.text) ?? ['', '', line.text];
	return <div><span className="text-faint">{clock(line.at)}</span> <span className={level && level !== 'info' ? 'text-warning' : ''}>{text}</span></div>;
});

/** The log of one part of the server. It follows the end, unless somebody has scrolled up to read. */
export function Log({ service }: { service: string }) {
	const { data } = useQuery(logQuery(useQueryClient(), service));
	const box = useRef<HTMLDivElement>(null), isAtEnd = useRef(true);
	useLayoutEffect(() => {
		if (box.current && isAtEnd.current) box.current.scrollTop = box.current.scrollHeight;
	}, [data]);
	return (
		<div ref={box} tabIndex={0} role="log" aria-label="The log" onScroll={({ currentTarget: log }) => { isAtEnd.current = log.scrollHeight - log.scrollTop - log.clientHeight < 40; }}
			className="flex-1 overflow-auto bg-deep px-4 py-3.5 font-mono text-[13px] leading-[1.65] wrap-anywhere whitespace-pre-wrap text-[#c9d6dd]">
			{data?.lines.map(line => <Line key={line.id} line={line} />)}
		</div>
	);
}
