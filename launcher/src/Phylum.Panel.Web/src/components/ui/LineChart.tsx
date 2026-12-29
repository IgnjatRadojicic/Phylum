import { useState, type PointerEvent } from 'react';
import { useElementWidth } from '../../hooks/other/useElementWidth';
import { findNearest, layOutHour, toLinePath, type ChartPoint } from '../../utils/chart';
import { formatClock } from '../../utils/format';
import Panel from './Panel';

const HEIGHT = 150, LEFT = 48, TOP = 14, BOTTOM = 122, MARGIN_RIGHT = 14, MIN_WIDTH = 300, TOOLTIP_HALF = 60;

interface LineChartProps {
	title: string;
	unit: string;
	points: ChartPoint[];
	/** The right end of the hour that is shown. */
	until: number;
}

/** One line over the last hour, with the value under the mouse. */
export default function LineChart({ title, unit, points, until }: LineChartProps) {
	const { ref, width: elementWidth } = useElementWidth<HTMLDivElement>(600);
	const [pointerX, setPointerX] = useState<number | null>(null);

	const width = Math.max(MIN_WIDTH, elementWidth), right = width - MARGIN_RIGHT;
	const { ticks, spots } = layOutHour(points, until, { left: LEFT, right, top: TOP, bottom: BOTTOM });
	const line = toLinePath(spots), first = spots[0], last = spots.at(-1);
	const hovered = pointerX === null ? null : findNearest(spots, pointerX);

	const handlePointerMove = (event: PointerEvent<HTMLDivElement>) => setPointerX(event.clientX - event.currentTarget.getBoundingClientRect().left);

	return (
		<Panel>
			<h2 className="flex border-b border-line px-4 py-3 font-semibold">{title}<span className="ml-auto font-normal">{last && last.value + unit}</span></h2>
			<div ref={ref} className="relative" onPointerMove={handlePointerMove} onPointerLeave={() => setPointerX(null)}>
				<svg viewBox={`0 0 ${width} ${HEIGHT}`} height={HEIGHT} role="img" aria-label={`${title} in the last hour, now ${last?.value ?? 0}${unit}`} className="block w-full fill-quiet text-[11px]">
					{ticks.map(({ value, y }) => (
						<g key={value}>
							<line x1={LEFT} x2={right} y1={y} y2={y} className="stroke-line" />
							<text x={LEFT - 8} y={y + 4} textAnchor="end">{value}</text>
						</g>
					))}
					<text x={LEFT} y={BOTTOM + 18}>1 h ago</text>
					<text x={right} y={BOTTOM + 18} textAnchor="end">now</text>
					{first && last && spots.length > 1 && (
						<>
							<path d={`${line} L${last.x} ${BOTTOM} L${first.x} ${BOTTOM}Z`} className="fill-accent opacity-10" />
							<path d={line} className="fill-none stroke-accent stroke-2" />
						</>
					)}
					{hovered && (
						<>
							<line x1={hovered.x} x2={hovered.x} y1={TOP} y2={BOTTOM} strokeDasharray="3 3" className="stroke-quiet" />
							<circle cx={hovered.x} cy={hovered.y} r={5} className="fill-accent stroke-side stroke-2" />
						</>
					)}
				</svg>
				{hovered && (
					<div role="tooltip" style={{ left: Math.min(right - TOOLTIP_HALF, Math.max(LEFT + TOOLTIP_HALF, hovered.x)) }}
						className="pointer-events-none absolute top-1 -translate-x-1/2 rounded border border-edge bg-raised px-2 py-0.5 text-[13px] whitespace-nowrap">
						{formatClock(hovered.at)}&ensp;{hovered.value}{unit}
					</div>
				)}
			</div>
		</Panel>
	);
}
