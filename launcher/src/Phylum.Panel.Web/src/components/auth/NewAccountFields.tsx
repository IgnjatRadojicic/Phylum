import { VALIDATION } from '../../constants/validation';
import type { PhoneSecretDto } from '../../models/auth/PhoneSecretDto';
import Button from '../ui/Button';
import FormError from '../ui/FormError';
import TextField from '../ui/TextField';
import PhoneSecret from './PhoneSecret';

interface NewAccountFieldsProps {
	phoneSecret: PhoneSecretDto | undefined;
	isPending: boolean;
	error: Error | null;
}

/** What every new account needs, whoever makes it. */
export default function NewAccountFields({ phoneSecret, isPending, error }: NewAccountFieldsProps) {
	return (
		<>
			<TextField label="Name" name="name" autoComplete="username" maxLength={VALIDATION.NAME_MAX} />
			<TextField label="Password" name="password" type="password" autoComplete="new-password" minLength={VALIDATION.PASSWORD_MIN} maxLength={VALIDATION.PASSWORD_MAX}
				hint={`${VALIDATION.PASSWORD_MIN} letters or more. A few words that do not belong together are good.`} />
			{phoneSecret && <PhoneSecret {...phoneSecret} />}
			<TextField label="The six digits that the app shows now" name="phoneCode" isCode inputMode="numeric" autoComplete="one-time-code" maxLength={VALIDATION.PHONE_CODE_MAX} />
			<FormError error={error} />
			<Button type="submit" variant="primary" disabled={isPending || !phoneSecret}>Make the account</Button>
		</>
	);
}
