import { useMutation, useQuery, useQueryClient } from '@tanstack/react-query';
import { SettingsAPIService } from '../../api_services/settings/SettingsAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';

export function useSettings() {
	const queryClient = useQueryClient();
	const settings = useQuery({
		queryKey: QUERY_KEYS.SETTINGS,
		queryFn: ({ signal }) => SettingsAPIService.getSettings(signal),
		gcTime: 0,  // The form begins with what is there when the page is opened, so never with an old answer
		refetchOnWindowFocus: false,
	});
	const saving = useMutation({
		mutationFn: SettingsAPIService.saveSettings,
		onSuccess: answer => queryClient.setQueryData(QUERY_KEYS.SETTINGS, answer),
	});
	return { answer: settings.data, error: saving.error ?? settings.error, save: saving.mutate, isSaving: saving.isPending, isSaved: saving.isSuccess && saving.data.problems.length === 0 };
}
