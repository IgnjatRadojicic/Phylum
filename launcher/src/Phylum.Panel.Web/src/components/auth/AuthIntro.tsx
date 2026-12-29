import type { ReactNode } from 'react';

export default function AuthIntro({ title, children }: { title: string; children: ReactNode }) {
	return (
		<>
			<title>{`${title} - Phylum`}</title>
			<h1 className="mb-2 font-title text-[22px]">{title}</h1>
			<p className="mb-5 text-quiet">{children}</p>
		</>
	);
}
