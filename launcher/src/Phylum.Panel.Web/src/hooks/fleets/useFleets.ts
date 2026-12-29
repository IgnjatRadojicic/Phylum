import { useMutation, useQuery, useQueryClient } from '@tanstack/react-query';
import { FleetsAPIService } from '../../api_services/fleets/FleetsAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';

/** How many fleets run, and how many should. */
export function useFleets() {
	const queryClient = useQueryClient();
	const fleets = useQuery({ queryKey: QUERY_KEYS.FLEETS, queryFn: ({ signal }) => FleetsAPIService.getFleets(signal), refetchOnWindowFocus: false });
	const saving = useMutation({ mutationFn: FleetsAPIService.setFleets, onSuccess: answer => queryClient.setQueryData(QUERY_KEYS.FLEETS, answer) });
	return { fleets: fleets.data, save: saving.mutate, isSaving: saving.isPending, error: saving.error ?? fleets.error };
}
