import { Navigate, useLocation } from 'react-router';
import { AuthAPIService } from '../../api_services/auth/AuthAPIService';
import AuthForm from '../../components/auth/AuthForm';
import AuthIntro from '../../components/auth/AuthIntro';
import NewAccountFields from '../../components/auth/NewAccountFields';
import { ROUTES } from '../../constants/routes';
import { useAuth } from '../../hooks/auth/useAuth';
import { useNewAccount } from '../../hooks/auth/useNewAccount';
import type { NewAccountForm } from '../../models/auth/AuthForms';

/** Where a link for a moderator leads. Its code is behind the "#", which a browser never sends along, so it is in no server's log. */
export default function JoinPage() {
	const { stage } = useAuth();
	const code = useLocation().hash.slice(1);
	const { createAccount, ...account } = useNewAccount<NewAccountForm>({
		origin: code,
		getSecret: () => AuthAPIService.getJoinSecret(code),
		create: (_, newAccount) => AuthAPIService.join(code, newAccount),
	});

	if (stage === 'codes') return <Navigate to={ROUTES.EMERGENCY_CODES} replace />;
	if (account.error && !account.phoneSecret) return <AuthIntro title="This link does not work">{account.error.message}</AuthIntro>;
	return (
		<>
			<AuthIntro title="Become a moderator">You can start and stop the server, look after the players and give commands. The link works once, so finish this in one go.</AuthIntro>
			<AuthForm onSubmit={createAccount}><NewAccountFields {...account} /></AuthForm>
		</>
	);
}
