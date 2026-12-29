import { useQuery } from '@tanstack/react-query';
import { PlayersAPIService } from '../../api_services/players/PlayersAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import { POLL_INTERVAL } from '../../constants/server';

export const usePlayer = (name: string) => useQuery({
	queryKey: QUERY_KEYS.PLAYER(name),
	queryFn: ({ signal }) => PlayersAPIService.getPlayer(name, signal),
	refetchInterval: POLL_INTERVAL.PLAYERS,
});
