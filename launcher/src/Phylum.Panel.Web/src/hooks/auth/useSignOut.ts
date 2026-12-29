import { useMutation, useQueryClient } from '@tanstack/react-query';
import { AuthAPIService } from '../../api_services/auth/AuthAPIService';

export function useSignOut() {
	const queryClient = useQueryClient();
	return useMutation({ mutationFn: AuthAPIService.signOut, onSuccess: () => queryClient.resetQueries() });  // Nothing stays for whoever comes next
}
