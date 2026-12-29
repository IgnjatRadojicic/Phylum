import { useMutation, useQueryClient } from '@tanstack/react-query';
import { ServerAPIService } from '../../api_services/server/ServerAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';

export function useServerAction() {
	const queryClient = useQueryClient();
	return useMutation({
		mutationFn: ServerAPIService.run,
		onSettled: () => queryClient.invalidateQueries({ queryKey: QUERY_KEYS.SERVER_STATUS }),
	});
}
