import { AuthAPIService } from '../../api_services/auth/AuthAPIService';
import AuthForm from '../../components/auth/AuthForm';
import AuthIntro from '../../components/auth/AuthIntro';
import Button from '../../components/ui/Button';
import FormError from '../../components/ui/FormError';
import TextField from '../../components/ui/TextField';
import { VALIDATION } from '../../constants/validation';
import { useSessionMutation } from '../../hooks/auth/useSessionMutation';

export default function SignInPage() {
	const { mutate: signIn, isPending, error } = useSessionMutation(AuthAPIService.signIn);
	return (
		<>
			<AuthIntro title="Sign in">This is where the host looks after the server. Players do not need it.</AuthIntro>
			<AuthForm onSubmit={signIn}>
				<TextField label="Name" name="name" autoComplete="username" maxLength={VALIDATION.NAME_MAX} autoFocus />
				<TextField label="Password" name="password" type="password" autoComplete="current-password" maxLength={VALIDATION.PASSWORD_MAX} />
				<FormError error={error} />
				<Button type="submit" variant="primary" disabled={isPending}>Next</Button>
			</AuthForm>
		</>
	);
}
