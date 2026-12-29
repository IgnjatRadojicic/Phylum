import { useMutation, useQuery, useQueryClient } from '@tanstack/react-query';
import { meQuery, send, setupQuery, Trouble } from '../api';
import { Box, Button, Field, Form, LinkButton, Narrow, Problem } from '../ui';

// The way in: the first account, then the password, then the phone. Which of them is shown, the panel says and not this page

export function Setup({ onMade }: { onMade: (codes: string[]) => void }) {
	const client = useQueryClient(), phone = useQuery(setupQuery);
	const make = useMutation({
		mutationFn: (fields: Record<string, string>) => send<string[]>('/setup', { ...fields, packed: phone.data?.packed }),
		onSuccess: onMade,
		onError: error => error instanceof Trouble && error.isTooOld && client.invalidateQueries(setupQuery),
	});
	return (
		<Narrow title="Your account" about={<>It is the first one here, so it can do everything. You need the code that the panel has written into its log:<br /><code className="font-mono text-sm">docker compose logs panel</code></>}>
			<Form onSend={make.mutate}>
				<Field label="Code from the log" name="setupCode" isCode autoComplete="off" maxLength={20} autoFocus />
				<Field label="Name" name="name" autoComplete="username" maxLength={32} />
				<Field label="Password" name="password" type="password" autoComplete="new-password" minLength={12} maxLength={200} hint="12 letters or more. A few words that do not belong together are good." />
				{phone.data && (
					<div className="grid grid-cols-[172px_1fr] items-center gap-4 text-sm text-quiet">
						<img src={phone.data.picture} alt="Picture for the app on your phone" className="w-[172px] rounded-md" />
						<div>Look at this with an app for sign-in codes on your phone, such as Aegis or Google Authenticator. Or type in: <code data-secret className="font-mono text-ink">{phone.data.secret}</code></div>
					</div>
				)}
				<Field label="The six digits that the app shows now" name="phoneCode" isCode inputMode="numeric" autoComplete="one-time-code" maxLength={7} />
				<Problem error={make.error ?? phone.error} />
				<Button type="submit" look="primary" disabled={make.isPending || !phone.data}>Make the account</Button>
			</Form>
		</Narrow>
	);
}

export const Codes = ({ codes, onKept }: { codes: string[]; onKept: () => void }) => (
	<Narrow title="Keep these codes" about="If you lose your phone, each of them lets you in once. They are shown only now, so write them down or put them where you keep your passwords.">
		<Box className="grid gap-4 px-6 py-[22px]">
			<ul data-codes className="columns-2 font-mono text-base leading-8">{codes.map(code => <li key={code}>{code}</li>)}</ul>
			<Button look="primary" onClick={onKept}>I have them. Sign in</Button>
		</Box>
	</Narrow>
);

export function SignIn() {
	const client = useQueryClient();
	const signIn = useMutation({ mutationFn: (fields: Record<string, string>) => send('/signin', fields), onSuccess: () => client.invalidateQueries(meQuery) });
	return (
		<Narrow title="Sign in" about="This is where the host looks after the server. Players do not need it.">
			<Form onSend={signIn.mutate}>
				<Field label="Name" name="name" autoComplete="username" maxLength={64} autoFocus />
				<Field label="Password" name="password" type="password" autoComplete="current-password" maxLength={200} />
				<Problem error={signIn.error} />
				<Button type="submit" look="primary" disabled={signIn.isPending}>Next</Button>
			</Form>
		</Narrow>
	);
}

export function SignInCode() {
	const client = useQueryClient(), again = () => client.invalidateQueries(meQuery);
	const give = useMutation({ mutationFn: (fields: Record<string, string>) => send('/signin/code', fields), onSuccess: again });
	const back = useMutation({ mutationFn: () => send('/signout'), onSuccess: again });
	return (
		<Narrow title="The code" about="Open the app on your phone that you set up for this, and type in the six digits it shows for Phylum.">
			<Form onSend={give.mutate}>
				<Field label="Code" name="code" isCode autoComplete="one-time-code" maxLength={20} autoFocus hint="Without your phone, one of your emergency codes does it as well. Each works once." />
				<Problem error={give.error} />
				<Button type="submit" look="primary" disabled={give.isPending}>Sign in</Button>
				<LinkButton onClick={() => back.mutate()}>Back to name and password</LinkButton>
			</Form>
		</Narrow>
	);
}
