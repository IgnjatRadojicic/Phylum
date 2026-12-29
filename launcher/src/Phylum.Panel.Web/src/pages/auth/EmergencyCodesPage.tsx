import AuthIntro from '../../components/auth/AuthIntro';
import Button from '../../components/ui/Button';
import Panel from '../../components/ui/Panel';
import { useAuth } from '../../hooks/auth/useAuth';

export default function EmergencyCodesPage() {
	const { emergencyCodes, forgetEmergencyCodes } = useAuth();
	return (
		<>
			<AuthIntro title="Keep these codes">
				If you lose your phone, each of them lets you in once. They are shown only now, so write them down or put them where you keep your passwords.
			</AuthIntro>
			<Panel className="grid gap-4 px-6 py-[22px]">
				<ul data-codes className="columns-2 font-mono text-base leading-8">{emergencyCodes?.map(code => <li key={code}>{code}</li>)}</ul>
				<Button variant="primary" onClick={forgetEmergencyCodes}>I have them. Sign in</Button>
			</Panel>
		</>
	);
}
