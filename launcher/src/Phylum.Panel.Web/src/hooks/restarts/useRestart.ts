import { useMutation, useQuery, useQueryClient } from '@tanstack/react-query';
import { RestartsAPIService } from '../../api_services/restarts/RestartsAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';

/** The restart at the same time each day. */
export function useRestart() {
	const queryClient = useQueryClient();
	const restart = useQuery({ queryKey: QUERY_KEYS.RESTART, queryFn: ({ signal }) => RestartsAPIService.getRestart(signal), gcTime: 0, refetchOnWindowFocus: false });
	const saving = useMutation({ mutationFn: RestartsAPIService.saveRestart, onSuccess: answer => queryClient.setQueryData(QUERY_KEYS.RESTART, answer) });
	return { restart: restart.data, save: saving.mutate, isSaving: saving.isPending, isSaved: saving.isSuccess, error: saving.error ?? restart.error };
}
