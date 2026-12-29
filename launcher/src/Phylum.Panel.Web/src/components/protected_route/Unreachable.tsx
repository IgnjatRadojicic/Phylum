import AuthIntro from '../auth/AuthIntro';
import Header from '../layout/Header';

export default function Unreachable() {
	return (
		<>
			<Header />
			<main className="mx-auto max-w-[460px] px-6 pt-12"><AuthIntro title="No answer">The panel does not answer. This page tries again by itself.</AuthIntro></main>
		</>
	);
}
