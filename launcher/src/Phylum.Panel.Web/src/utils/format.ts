import type { ServerAction } from '../models/server/ServerStatusDto';
import { DOOR } from '../constants/server';

const BYTES_PER_MB = 1048576;
const dateTime = new Intl.DateTimeFormat('sv-SE', { dateStyle: 'short', timeStyle: 'medium' });  // 2026-12-29 14:05:09
const clock = new Intl.DateTimeFormat('sv-SE', { timeStyle: 'medium' });

/** In the host's own time, as all times here. */
export const formatDateTime = (time: string) => dateTime.format(new Date(time));

export const formatClock = (time: string) => clock.format(new Date(time));

export function formatDuration(from: string, until: number) {
	const minutes = Math.max(0, Math.floor((until - Date.parse(from)) / 60000));
	if (minutes < 60) return `${minutes} min`;
	return minutes < 2880 ? `${Math.floor(minutes / 60)} h ${minutes % 60} min` : `${Math.floor(minutes / 1440)} days`;
}

/** For sums, where hours can be compared better than days. */
export function formatHours(seconds: number) {
	const minutes = Math.floor(seconds / 60);
	return minutes < 60 ? `${minutes} min` : `${formatNumber(Math.floor(minutes / 60))} h ${minutes % 60} min`;
}

export const formatNumber = (number: number) => number.toLocaleString('en');

export const toMegabytes = (bytes: number) => Math.round(bytes / BYTES_PER_MB);

export const formatSize = (bytes: number) => bytes < BYTES_PER_MB ? `${Math.ceil(bytes / 1024)} KB` : `${formatNumber(toMegabytes(bytes))} MB`;

/** "fleet-2" is "Fleet 2" for people. */
export const formatService = (service: string) => service === DOOR ? 'Door' : service.replace('fleet-', 'Fleet ');

export const ACTION_IN_PROGRESS: Record<ServerAction, string> = {
	Start: 'Starting',
	Stop: 'Stopping. Everybody gets their progress first',
	Restart: 'Restarting. Everybody gets their progress first',
};
