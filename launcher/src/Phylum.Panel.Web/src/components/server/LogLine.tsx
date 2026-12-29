import { memo } from 'react';
import type { LogLineDto } from '../../models/server/LogDto';
import { formatClock } from '../../utils/format';
import { parseLogText } from '../../utils/log';

/** Drawn once: a line never changes, and there can be thousands. React puts it in as text, never as HTML, as a log can have anything in it. */
const LogLine = memo(function LogLine({ at, text }: LogLineDto) {
	const { message, isWarning } = parseLogText(text);
	return <div><span className="text-faint">{formatClock(at)}</span> <span className={isWarning ? 'text-warning' : undefined}>{message}</span></div>;
});

export default LogLine;
