import { MutationCache, QueryCache, QueryClient } from '@tanstack/react-query';
import { QUERY_KEYS } from '../constants/queryKeys';
import { ApiError } from '../types/api/ApiError';

/** Whatever is refused because nobody is signed in any more leads back to the way in. */
function onError(error: Error) {
	if (error instanceof ApiError && error.status === 401) void queryClient.invalidateQueries({ queryKey: QUERY_KEYS.SESSION });
}

export const queryClient: QueryClient = new QueryClient({
	queryCache: new QueryCache({ onError }),
	mutationCache: new MutationCache({ onError }),
	defaultOptions: { queries: { retry: false } },  // Most ask again in a few seconds anyway
});
