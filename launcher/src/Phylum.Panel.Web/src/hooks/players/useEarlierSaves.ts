import { useQuery } from '@tanstack/react-query';
import { PlayersAPIService } from '../../api_services/players/PlayersAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';

export const useEarlierSaves = (name: string) => useQuery({ queryKey: QUERY_KEYS.EARLIER_SAVES(name), queryFn: ({ signal }) => PlayersAPIService.getEarlierSaves(name, signal) });
