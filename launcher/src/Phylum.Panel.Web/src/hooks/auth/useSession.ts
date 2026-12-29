import { useQuery } from '@tanstack/react-query';
import { AuthAPIService } from '../../api_services/auth/AuthAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import { POLL_INTERVAL } from '../../constants/server';

export const useSession = () => useQuery({
	queryKey: QUERY_KEYS.SESSION,
	queryFn: ({ signal }) => AuthAPIService.getSession(signal),
	refetchInterval: ({ state }) => state.error ? POLL_INTERVAL.WHILE_UNREACHABLE : false,
});
