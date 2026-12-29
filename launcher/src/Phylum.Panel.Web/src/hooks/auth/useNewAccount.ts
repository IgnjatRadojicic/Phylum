import { useMutation, useQuery, useQueryClient, type QueryFunctionContext } from '@tanstack/react-query';
import { QUERY_KEYS } from '../../constants/queryKeys';
import type { NewAccountForm } from '../../models/auth/AuthForms';
import type { NewAccountDto } from '../../models/auth/NewAccountDto';
import type { PhoneSecretDto } from '../../models/auth/PhoneSecretDto';
import { ApiError } from '../../types/api/ApiError';
import { useAuth } from './useAuth';

interface NewAccountOptions<TForm> {
	/** What the account is made with: "setup", or the code from a link. */
	origin: string;
	getSecret: (context: QueryFunctionContext) => Promise<PhoneSecretDto>;
	/** Gives the emergency codes. */
	create: (form: TForm, account: NewAccountDto) => Promise<string[]>;
}

/** The secret for the phone, and making an account with it. */
export function useNewAccount<TForm extends NewAccountForm>({ origin, getSecret, create }: NewAccountOptions<TForm>) {
	const queryClient = useQueryClient();
	const { showEmergencyCodes } = useAuth();
	const queryKey = QUERY_KEYS.PHONE_SECRET(origin);
	const phone = useQuery({
		queryKey,
		queryFn: getSecret,
		staleTime: Infinity,  // A new picture while somebody looks at the old one with the phone would make its codes wrong
	});
	const creation = useMutation({
		mutationFn: (form: TForm) => create(form, { name: form.name, password: form.password, phoneCode: form.phoneCode, packed: phone.data?.packed ?? '' }),
		onSuccess: codes => {
			showEmergencyCodes(codes);  // First: from now on there is an account, and this page is gone
			return queryClient.invalidateQueries({ queryKey: QUERY_KEYS.SESSION });
		},
		onError: error => {
			if (error instanceof ApiError && error.isTooOld) void queryClient.invalidateQueries({ queryKey });
		},
	});
	return { phoneSecret: phone.data, createAccount: creation.mutate, isPending: creation.isPending, error: creation.error ?? phone.error };
}
