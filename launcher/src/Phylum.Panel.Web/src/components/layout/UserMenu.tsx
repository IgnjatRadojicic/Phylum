import { useAuth } from '../../hooks/auth/useAuth';
import { useSignOut } from '../../hooks/auth/useSignOut';
import TextButton from '../ui/TextButton';

export default function UserMenu() {
	const { name } = useAuth();
	const { mutate: signOut } = useSignOut();
	return (
		<div className="ml-auto flex items-center gap-4 text-quiet">
			<span><span className="max-sm:hidden">Signed in as </span><b className="text-ink">{name}</b></span>
			<TextButton onClick={() => signOut()}>Sign out</TextButton>
		</div>
	);
}
