import { useMutation, useQueryClient } from '@tanstack/react-query';
import { QUERY_KEYS } from '../../constants/queryKeys';

/** Something that changes how far somebody has come. Where that leads, the panel is asked afterwards, and ProtectedRoute goes there. */
export function useSessionMutation<TForm = void>(mutationFn: (form: TForm) => Promise<void>) {
	const queryClient = useQueryClient();
	return useMutation({ mutationFn, onSuccess: () => queryClient.invalidateQueries({ queryKey: QUERY_KEYS.SESSION }) });
}
