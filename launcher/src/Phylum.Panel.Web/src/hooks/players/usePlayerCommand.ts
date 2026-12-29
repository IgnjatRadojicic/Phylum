import { useMutation, useQueryClient } from '@tanstack/react-query';
import { ServerAPIService } from '../../api_services/server/ServerAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';

/** Does something about a player, with the same commands as in the console. */
export function usePlayerCommand() {
	const queryClient = useQueryClient();
	return useMutation({ mutationFn: ServerAPIService.command, onSettled: () => queryClient.invalidateQueries({ queryKey: QUERY_KEYS.PLAYERS }) });
}
