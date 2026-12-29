import AuthIntro from '../../components/auth/AuthIntro';
import PhoneSecret from '../../components/auth/PhoneSecret';
import Button from '../../components/ui/Button';
import Form from '../../components/ui/Form';
import FormError from '../../components/ui/FormError';
import TextField from '../../components/ui/TextField';
import { VALIDATION } from '../../constants/validation';
import { useSetup } from '../../hooks/auth/useSetup';

export default function SetupPage() {
	const { phoneSecret, setUp, isPending, error } = useSetup();
	return (
		<>
			<AuthIntro title="Your account">
				It is the first one here, so it can do everything. You need the code that the panel has written into its log:<br />
				<code className="font-mono text-sm">docker compose logs panel</code>
			</AuthIntro>
			<Form onSubmit={setUp}>
				<TextField label="Code from the log" name="setupCode" isCode autoComplete="off" maxLength={VALIDATION.SETUP_CODE_MAX} autoFocus />
				<TextField label="Name" name="name" autoComplete="username" maxLength={VALIDATION.NAME_MAX} />
				<TextField label="Password" name="password" type="password" autoComplete="new-password" minLength={VALIDATION.PASSWORD_MIN} maxLength={VALIDATION.PASSWORD_MAX}
					hint={`${VALIDATION.PASSWORD_MIN} letters or more. A few words that do not belong together are good.`} />
				{phoneSecret && <PhoneSecret {...phoneSecret} />}
				<TextField label="The six digits that the app shows now" name="phoneCode" isCode inputMode="numeric" autoComplete="one-time-code" maxLength={VALIDATION.PHONE_CODE_MAX} />
				<FormError error={error} />
				<Button type="submit" variant="primary" disabled={isPending || !phoneSecret}>Make the account</Button>
			</Form>
		</>
	);
}
