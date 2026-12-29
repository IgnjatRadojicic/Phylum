import { AuthAPIService } from '../../api_services/auth/AuthAPIService';
import AuthForm from '../../components/auth/AuthForm';
import AuthIntro from '../../components/auth/AuthIntro';
import NewAccountFields from '../../components/auth/NewAccountFields';
import TextField from '../../components/ui/TextField';
import { VALIDATION } from '../../constants/validation';
import { useNewAccount } from '../../hooks/auth/useNewAccount';
import type { SetupForm } from '../../models/auth/AuthForms';

export default function SetupPage() {
	const { createAccount, ...account } = useNewAccount<SetupForm>({
		origin: 'setup',
		getSecret: ({ signal }) => AuthAPIService.getSetupSecret(signal),
		create: (form, newAccount) => AuthAPIService.setUp(form.setupCode, newAccount),
	});
	return (
		<>
			<AuthIntro title="Your account">
				It is the first one here, so it can do everything. You need the code that the panel has written into its log:<br />
				<code className="font-mono text-sm">docker compose logs panel</code>
			</AuthIntro>
			<AuthForm onSubmit={createAccount}>
				<TextField label="Code from the log" name="setupCode" isCode autoComplete="off" maxLength={VALIDATION.SETUP_CODE_MAX} autoFocus />
				<NewAccountFields {...account} />
			</AuthForm>
		</>
	);
}
