import { useQuery, useQueryClient } from '@tanstack/react-query';
import { ServerAPIService } from '../../api_services/server/ServerAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import { POLL_INTERVAL } from '../../constants/server';
import { appendLogPart, type LogHistory } from '../../utils/log';

/** Asks only for what has come since the last time, and puts it below what is there. */
export function useServiceLog(service: string) {
	const queryClient = useQueryClient();
	const queryKey = QUERY_KEYS.SERVER_LOG(service);
	return useQuery({
		queryKey,
		queryFn: async ({ signal }) => {
			const history = queryClient.getQueryData<LogHistory>(queryKey);
			return appendLogPart(history, await ServerAPIService.getLog(service, history?.next, signal));
		},
		refetchInterval: POLL_INTERVAL.LOG,
		structuralSharing: false,
	});
}
