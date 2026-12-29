import { keepPreviousData, useQuery } from '@tanstack/react-query';
import { useDeferredValue } from 'react';
import { PlayersAPIService } from '../../api_services/players/PlayersAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import { POLL_INTERVAL } from '../../constants/server';

/** @param search The server looks for it: it can have more players than this page gets. */
export function usePlayers(search: string) {
	const wanted = useDeferredValue(search.trim());
	return useQuery({
		queryKey: QUERY_KEYS.PLAYER_LIST(wanted),
		queryFn: ({ signal }) => PlayersAPIService.getPlayers(wanted, signal),
		refetchInterval: POLL_INTERVAL.PLAYERS,
		placeholderData: keepPreviousData,  // Else the list would vanish with each letter
	});
}
