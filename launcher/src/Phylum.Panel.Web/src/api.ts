import { queryOptions, type QueryClient } from '@tanstack/react-query';

// What the panel's C# side answers. The same names are in Phylum.Panel/Api and Phylum.Switch/SwitchTalk.cs
export type Me = { stage: 'setup' | 'signin' | 'code' | 'in'; name: string | null };
export type PhoneSecret = { secret: string; picture: string; packed: string };
export type Service = { name: string; isRunning: boolean; since: string | null; processor: number; memory: number; memoryLimit: number };
export type Act = 'Start' | 'Stop' | 'Restart';
export type Server = { services: Service[]; doing: Act | null; problem: string | null };
export type Moment = { at: string; processor: number; memory: number };
export type DiaryEntry = { id: number; at: string; who: string; what: string };
export type LogLine = { id: number; at: string; text: string };
type LogPart = { lines: { at: string; text: string }[]; next: string };
type Log = { lines: LogLine[]; next: string };

/** Something the panel refused or could not do. Its message is meant for the host. */
export class Trouble extends Error {
	constructor(message: string, readonly status: number, readonly isTooOld = false) { super(message); }
}

async function ask<T>(place: string, init?: RequestInit): Promise<T> {
	const answer = await fetch('/api' + place, init).catch(() => { throw new Trouble('The panel does not answer', 0); });
	const text = await answer.text();
	const body = answer.headers.get('Content-Type')?.includes('json') && text ? JSON.parse(text) : undefined;
	if (!answer.ok) throw new Trouble(body?.problem ?? 'That did not work', answer.status, body?.isTooOld);
	return body as T;
}

export const send = <T = void>(place: string, body: object = {}) =>
	ask<T>(place, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });

export const meQuery = queryOptions({ queryKey: ['me'], queryFn: ({ signal }) => ask<Me>('/me', { signal }), refetchInterval: ({ state }) => state.error ? 3000 : false });

// Never asked for again by itself: a new picture while somebody looks at the old one with the phone would make its codes wrong
export const setupQuery = queryOptions({ queryKey: ['setup'], queryFn: ({ signal }) => ask<PhoneSecret>('/setup', { signal }), staleTime: Infinity });

export const serverQuery = queryOptions({ queryKey: ['server'], queryFn: ({ signal }) => ask<Server>('/server', { signal }), refetchInterval: 3000 });

export const hourQuery = queryOptions({ queryKey: ['hour'], queryFn: ({ signal }) => ask<Moment[]>('/server/hour', { signal }), refetchInterval: 15000 });

export const diaryQuery = queryOptions({ queryKey: ['diary'], queryFn: ({ signal }) => ask<DiaryEntry[]>('/diary', { signal }) });

const mostLines = 2000;

/** Asks only for what has come since the last time, and puts it below what is there. */
export const logQuery = (client: QueryClient, service: string) => {
	const queryKey = ['log', service];
	return queryOptions({
		queryKey,
		queryFn: async ({ signal }): Promise<Log> => {
			const old = client.getQueryData<Log>(queryKey);
			const part = await ask<LogPart>(`/server/log/${service}?after=${encodeURIComponent(old?.next ?? '')}`, { signal });
			if (old && !part.lines.length) return old;
			const first = (old?.lines.at(-1)?.id ?? -1) + 1;
			return { lines: [...(old?.lines ?? []), ...part.lines.map((line, i) => ({ ...line, id: first + i }))].slice(-mostLines), next: part.next };
		},
		refetchInterval: 2000,
		structuralSharing: false,
	});
};
