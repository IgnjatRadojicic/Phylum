import { useQuery } from '@tanstack/react-query';
import { ServerAPIService } from '../../api_services/server/ServerAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import { POLL_INTERVAL } from '../../constants/server';

/** All who use it share one answer, so it is asked for only once. */
export const useServerStatus = () => useQuery({
	queryKey: QUERY_KEYS.SERVER_STATUS,
	queryFn: ({ signal }) => ServerAPIService.getStatus(signal),
	refetchInterval: POLL_INTERVAL.STATUS,
});
