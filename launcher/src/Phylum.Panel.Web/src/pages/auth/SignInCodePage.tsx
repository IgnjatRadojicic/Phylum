import { AuthAPIService } from '../../api_services/auth/AuthAPIService';
import AuthForm from '../../components/auth/AuthForm';
import AuthIntro from '../../components/auth/AuthIntro';
import Button from '../../components/ui/Button';
import FormError from '../../components/ui/FormError';
import TextButton from '../../components/ui/TextButton';
import TextField from '../../components/ui/TextField';
import { VALIDATION } from '../../constants/validation';
import { useSessionMutation } from '../../hooks/auth/useSessionMutation';

export default function SignInCodePage() {
	const { mutate: giveCode, isPending, error } = useSessionMutation(AuthAPIService.giveCode);
	const { mutate: goBack } = useSessionMutation(AuthAPIService.signOut);
	return (
		<>
			<AuthIntro title="The code">Open the app on your phone that you set up for this, and type in the six digits it shows for Phylum.</AuthIntro>
			<AuthForm onSubmit={giveCode}>
				<TextField label="Code" name="code" isCode autoComplete="one-time-code" maxLength={VALIDATION.SIGN_IN_CODE_MAX} autoFocus
					hint="Without your phone, one of your emergency codes does it as well. Each works once." />
				<FormError error={error} />
				<Button type="submit" variant="primary" disabled={isPending}>Sign in</Button>
				<TextButton onClick={() => goBack()}>Back to name and password</TextButton>
			</AuthForm>
		</>
	);
}
