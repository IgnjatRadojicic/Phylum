import { useQuery } from '@tanstack/react-query';
import { ServerAPIService } from '../../api_services/server/ServerAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import { POLL_INTERVAL } from '../../constants/server';

export const useServerUsage = () => useQuery({
	queryKey: QUERY_KEYS.SERVER_USAGE,
	queryFn: ({ signal }) => ServerAPIService.getUsage(signal),
	refetchInterval: POLL_INTERVAL.USAGE,
});
