import { useEffect, useRef, useState, type PointerEvent } from 'react';
import type { Moment } from '../api';
import { Box } from '../ui';

const height = 150, left = 48, top = 14, bottom = 122, hour = 3600000;

function useWidth() {
	const box = useRef<HTMLDivElement>(null), [width, setWidth] = useState(600);
	useEffect(() => {
		const watch = new ResizeObserver(([one]) => one && setWidth(Math.max(300, one.contentRect.width)));
		if (box.current) watch.observe(box.current);
		return () => watch.disconnect();
	}, []);
	return [box, width] as const;
}

/** A round number above the highest value. */
function endOfScale(highest: number) {
	const step = 10 ** Math.floor(Math.log10(highest));
	return step * ([1, 2, 4, 6, 8].find(n => n * step >= highest) ?? 10);
}

/** One line over the last hour. */
export function Chart({ title, unit, moments = [], pick }: { title: string; unit: string; moments?: Moment[]; pick: 'processor' | 'memory' }) {
	const [box, width] = useWidth(), [near, setNear] = useState<number | null>(null);
	const right = width - 14, most = endOfScale(Math.max(1, ...moments.map(one => one[pick]))), end = Date.now();
	const x = (one: Moment) => left + (right - left) * Math.min(1, Math.max(0, 1 - (end - Date.parse(one.at)) / hour));
	const y = (value: number) => bottom - (bottom - top) * value / most;
	const line = moments.map((one, i) => `${i ? 'L' : 'M'}${x(one).toFixed(1)} ${y(one[pick]).toFixed(1)}`).join(' ');
	const first = moments[0], last = moments.at(-1), shown = near === null ? undefined : moments[near];

	const point = (event: PointerEvent<HTMLDivElement>) => {
		if (!moments.length) return;
		const at = event.clientX - event.currentTarget.getBoundingClientRect().left;
		setNear(moments.reduce((best, one, i) => Math.abs(x(one) - at) < Math.abs(x(moments[best]!) - at) ? i : best, 0));
	};
	return (
		<Box>
			<h2 className="flex border-b border-line px-4 py-3 font-semibold">{title}<span className="ml-auto font-normal">{last && last[pick] + unit}</span></h2>
			<div ref={box} className="relative" onPointerMove={point} onPointerLeave={() => setNear(null)}>
				<svg viewBox={`0 0 ${width} ${height}`} height={height} role="img" aria-label={`${title} in the last hour, now ${last?.[pick] ?? 0}${unit}`} className="block w-full fill-quiet text-[11px]">
					{[0, most / 2, most].map(value => (
						<g key={value}>
							<line x1={left} x2={right} y1={y(value)} y2={y(value)} className="stroke-line" />
							<text x={left - 8} y={y(value) + 4} textAnchor="end">{value}</text>
						</g>
					))}
					<text x={left} y={bottom + 18}>1 h ago</text>
					<text x={right} y={bottom + 18} textAnchor="end">now</text>
					{first && last && moments.length > 1 && (
						<>
							<path d={`${line} L${x(last)} ${bottom} L${x(first)} ${bottom}Z`} className="fill-accent opacity-10" />
							<path d={line} className="fill-none stroke-accent stroke-2" />
						</>
					)}
					{shown && (
						<>
							<line x1={x(shown)} x2={x(shown)} y1={top} y2={bottom} strokeDasharray="3 3" className="stroke-quiet" />
							<circle cx={x(shown)} cy={y(shown[pick])} r={5} className="fill-accent stroke-side stroke-2" />
						</>
					)}
				</svg>
				{shown && (
					<div style={{ left: Math.min(right - 60, Math.max(left + 60, x(shown))) }} className="pointer-events-none absolute top-1 -translate-x-1/2 rounded border border-edge bg-raised px-2 py-0.5 text-[13px] whitespace-nowrap">
						{new Date(shown.at).toLocaleTimeString([], { hour12: false })}&ensp;{shown[pick]}{unit}
					</div>
				)}
			</div>
		</Box>
	);
}
