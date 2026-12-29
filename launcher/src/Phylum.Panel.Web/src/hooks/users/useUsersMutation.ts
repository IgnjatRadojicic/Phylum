import { useMutation, useQueryClient } from '@tanstack/react-query';
import { QUERY_KEYS } from '../../constants/queryKeys';

/** Something that changes who may sign in. The lists are asked for again afterwards. */
export function useUsersMutation<TInput, TResult>(mutationFn: (input: TInput) => Promise<TResult>) {
	const queryClient = useQueryClient();
	return useMutation({ mutationFn, onSettled: () => queryClient.invalidateQueries({ queryKey: QUERY_KEYS.USERS }) });
}
