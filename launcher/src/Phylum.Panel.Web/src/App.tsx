import { useMutation, useQuery, useQueryClient } from '@tanstack/react-query';
import { useEffect, useState, type ReactNode } from 'react';
import logo from '../../Phylum.Launcher.Desktop/Assets/phylum-logo.png';
import { meQuery, send } from './api';
import { Diary } from './pages/Diary';
import { Overview } from './pages/Overview';
import { Codes, Setup, SignIn, SignInCode } from './pages/Way';
import { go, usePlace } from './place';
import { LinkButton, Narrow } from './ui';

const areas = [
	{ place: '/', name: 'Overview', Page: Overview },
	{ place: '/diary', name: 'Diary', Page: Diary },
];

export function App() {
	const client = useQueryClient(), me = useQuery(meQuery);
	// They are kept here and not on the setup page: that one is gone as soon as there is an account
	const [codes, setCodes] = useState<string[] | null>(null);
	if (codes) return <Frame><Codes codes={codes} onKept={() => { setCodes(null); client.invalidateQueries(meQuery); }} /></Frame>;
	if (!me.data) return <Frame>{me.error && <Narrow title="No answer" about="The panel does not answer. This page tries again by itself." />}</Frame>;
	switch (me.data.stage) {
		case 'setup': return <Frame><Setup onMade={setCodes} /></Frame>;
		case 'signin': return <Frame><SignIn /></Frame>;
		case 'code': return <Frame><SignInCode /></Frame>;
		case 'in': return <Inside name={me.data.name ?? ''} />;
	}
}

function Inside({ name }: { name: string }) {
	const client = useQueryClient(), place = usePlace(), area = areas.find(one => one.place === place);
	const signOut = useMutation({ mutationFn: () => send('/signout'), onSuccess: () => client.resetQueries() });  // Nothing stays for whoever comes next
	useEffect(() => { document.title = `${area?.name ?? 'Not here'} - Phylum`; }, [area]);
	return (
		<Frame
			who={<div className="ml-auto flex items-center gap-4 text-quiet"><span><span className="max-sm:hidden">Signed in as </span><b className="text-ink">{name}</b></span><LinkButton onClick={() => signOut.mutate()}>Sign out</LinkButton></div>}
			nav={(
				<nav className="border-b border-line bg-side">
					<div className="mx-auto flex max-w-[1280px] gap-1 overflow-x-auto px-6">
						{areas.map(one => (
							<a key={one.place} href={one.place} aria-current={one === area ? 'page' : undefined}
								onClick={event => { if (!event.ctrlKey && !event.metaKey && !event.shiftKey) { event.preventDefault(); go(one.place); } }}
								className="border-b-2 border-transparent px-4 pt-3 pb-2.5 font-semibold whitespace-nowrap text-quiet hover:bg-button hover:text-ink aria-[current]:border-accent aria-[current]:text-ink">{one.name}</a>
						))}
					</div>
				</nav>
			)}>
			{area ? <main className="mx-auto max-w-[1280px] px-6 pt-7 pb-16"><area.Page /></main> : <Narrow title="Not here" about="There is no such page." />}
		</Frame>
	);
}

const Frame = ({ who, nav, children }: { who?: ReactNode; nav?: ReactNode; children?: ReactNode }) => (
	<>
		<header>
			<div className="border-b border-line bg-side">
				<div className="mx-auto flex h-16 max-w-[1280px] items-center gap-3.5 px-6"><img src={logo} alt="" className="h-[46px]" /><span className="font-title text-[19px] tracking-[2px]">PHYLUM</span>{who}</div>
			</div>
			{nav}
		</header>
		{children}
	</>
);
