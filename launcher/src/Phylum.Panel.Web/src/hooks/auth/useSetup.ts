import { useMutation, useQuery, useQueryClient } from '@tanstack/react-query';
import { AuthAPIService } from '../../api_services/auth/AuthAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import type { SetupForm } from '../../models/auth/AuthForms';
import { ApiError } from '../../types/api/ApiError';
import { useAuth } from './useAuth';

/** The first account: the secret for the phone, and making the account with it. */
export function useSetup() {
	const queryClient = useQueryClient();
	const { showEmergencyCodes } = useAuth();
	const phone = useQuery({
		queryKey: QUERY_KEYS.PHONE_SECRET,
		queryFn: ({ signal }) => AuthAPIService.getPhoneSecret(signal),
		staleTime: Infinity,  // A new picture while somebody looks at the old one with the phone would make its codes wrong
	});
	const setUp = useMutation({
		mutationFn: (form: SetupForm) => AuthAPIService.setUp(form, phone.data?.packed ?? ''),
		onSuccess: codes => {
			showEmergencyCodes(codes);  // First: from now on there is an account, and this page is gone
			return queryClient.invalidateQueries({ queryKey: QUERY_KEYS.SESSION });
		},
		onError: error => {
			if (error instanceof ApiError && error.isTooOld) void queryClient.invalidateQueries({ queryKey: QUERY_KEYS.PHONE_SECRET });
		},
	});
	return { phoneSecret: phone.data, setUp: setUp.mutate, isPending: setUp.isPending, error: setUp.error ?? phone.error };
}
