import { API } from '../constants/api';
import { ApiError } from '../types/api/ApiError';

interface ProblemBody {
	problem?: string;
	isTooOld?: boolean;
}

async function request<T>(path: string, init: RequestInit): Promise<T> {
	const response = await fetch(API.BASE_URL + path, init).catch((cause: unknown) => {
		if (init.signal?.aborted) throw cause;
		throw new ApiError('The panel does not answer', 0);
	});
	const isJson = response.headers.get('Content-Type')?.includes('json') ?? false;
	const text = await response.text();
	const body: unknown = isJson && text ? JSON.parse(text) : undefined;
	if (!response.ok) {
		const { problem, isTooOld } = (body ?? {}) as ProblemBody;
		throw new ApiError(problem ?? 'That did not work', response.status, isTooOld);
	}
	return body as T;
}

// Who is signed in is in a cookie that no script can read, so there is no token to look after here
export const apiGet = <T>(path: string, signal?: AbortSignal) => request<T>(path, { signal });

export const apiPost = <T = void>(path: string, body: object = {}) =>
	request<T>(path, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
