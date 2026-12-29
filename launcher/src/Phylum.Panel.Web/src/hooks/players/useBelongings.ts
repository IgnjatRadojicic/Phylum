import { useQuery } from '@tanstack/react-query';
import { PlayersAPIService } from '../../api_services/players/PlayersAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import { POLL_INTERVAL } from '../../constants/server';

/** The heroes and items of a player, and what an admin gives or takes. */
export const useBelongings = (name: string) => useQuery({
	queryKey: QUERY_KEYS.BELONGINGS(name),
	queryFn: ({ signal }) => PlayersAPIService.getBelongings(name, signal),
	refetchInterval: POLL_INTERVAL.PLAYERS,
});
