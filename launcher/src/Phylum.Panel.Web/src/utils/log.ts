import { MAX_LOG_LINES } from '../constants/server';
import type { LogLineDto, LogPartDto } from '../models/server/LogDto';

export interface LogEntry extends LogLineDto {
	/** Counts up, as two lines can be the same. */
	id: number;
}

export interface LogHistory {
	lines: LogEntry[];
	next: string;
}

export function appendLogPart(history: LogHistory | undefined, part: LogPartDto): LogHistory {
	if (history && part.lines.length === 0) return history;  // The very same one, so that nothing is drawn again
	const lines = history?.lines ?? [];
	const firstId = (lines.at(-1)?.id ?? -1) + 1;
	return { lines: [...lines, ...part.lines.map((line, i) => ({ ...line, id: firstId + i }))].slice(-MAX_LOG_LINES), next: part.next };
}

/** Takes off what the server's programs put in front of each line: their own clock, the level and where it came from. */
export function parseLogText(text: string) {
	const [, level, message = text] = /^(?:\d\d:\d\d:\d\d )?(?:(info|warn|fail|crit): [\w.]+\[\d+\] ?)?(.*)$/.exec(text) ?? [];
	return { message, isWarning: level !== undefined && level !== 'info' };
}
