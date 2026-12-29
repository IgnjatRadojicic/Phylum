import { useQuery } from '@tanstack/react-query';
import { PlayersAPIService } from '../../api_services/players/PlayersAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import { POLL_INTERVAL } from '../../constants/server';

export const usePlayers = () => useQuery({ queryKey: QUERY_KEYS.PLAYERS, queryFn: ({ signal }) => PlayersAPIService.getPlayers(signal), refetchInterval: POLL_INTERVAL.PLAYERS });
