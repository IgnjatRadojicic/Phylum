import { useMutation, useQuery, useQueryClient } from '@tanstack/react-query';
import { BackupsAPIService } from '../../api_services/backups/BackupsAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import { POLL_INTERVAL } from '../../constants/server';

export function useBackups() {
	const queryClient = useQueryClient();
	const backups = useQuery({ queryKey: QUERY_KEYS.BACKUPS, queryFn: ({ signal }) => BackupsAPIService.getBackups(signal), refetchInterval: POLL_INTERVAL.PLAYERS });
	const making = useMutation({ mutationFn: BackupsAPIService.makeBackup, onSuccess: answer => queryClient.setQueryData(QUERY_KEYS.BACKUPS, answer) });
	const goingBack = useMutation({ mutationFn: BackupsAPIService.goBackTo, onSettled: () => queryClient.invalidateQueries({ queryKey: QUERY_KEYS.SERVER_STATUS }) });
	return {
		backups: backups.data,
		error: making.error ?? goingBack.error ?? backups.error,
		makeBackup: making.mutate,
		goBackTo: goingBack.mutate,
		isPending: making.isPending || goingBack.isPending,
	};
}
