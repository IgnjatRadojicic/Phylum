import type { PhoneSecretDto } from '../../models/auth/PhoneSecretDto';

export default function PhoneSecret({ secret, picture }: Pick<PhoneSecretDto, 'secret' | 'picture'>) {
	return (
		<div className="grid grid-cols-[172px_1fr] items-center gap-4 text-sm text-quiet">
			<img src={picture} alt="Picture for the app on your phone" className="w-[172px] rounded-md" />
			<div>
				Look at this with an app for sign-in codes on your phone, such as Aegis or Google Authenticator. Or type in: <code data-secret className="font-mono text-ink">{secret}</code>
			</div>
		</div>
	);
}
