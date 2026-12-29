const HOUR = 3600000;

export interface ChartPoint {
	at: string;
	value: number;
}

export interface ChartArea {
	left: number;
	right: number;
	top: number;
	bottom: number;
}

/** A round number, not below the highest value. */
export function roundUpScale(highest: number) {
	const step = 10 ** Math.floor(Math.log10(highest));
	return step * ([1, 2, 4, 6, 8].find(n => n * step >= highest) ?? 10);
}

/** Where each value of the last hour lies in the picture. */
export function layOutHour(points: ChartPoint[], until: number, { left, right, top, bottom }: ChartArea) {
	const max = roundUpScale(Math.max(1, ...points.map(point => point.value)));
	const toY = (value: number) => bottom - (bottom - top) * value / max;
	const toX = (at: string) => left + (right - left) * Math.min(1, Math.max(0, 1 - (until - Date.parse(at)) / HOUR));
	return { ticks: [0, max / 2, max].map(value => ({ value, y: toY(value) })), spots: points.map(point => ({ ...point, x: toX(point.at), y: toY(point.value) })) };
}

export type ChartSpot = ReturnType<typeof layOutHour>['spots'][number];

export const toLinePath = (spots: ChartSpot[]) => spots.map(({ x, y }, i) => `${i ? 'L' : 'M'}${x.toFixed(1)} ${y.toFixed(1)}`).join(' ');

export const findNearest = (spots: ChartSpot[], x: number) =>
	spots.reduce<ChartSpot | null>((best, spot) => !best || Math.abs(spot.x - x) < Math.abs(best.x - x) ? spot : best, null);
