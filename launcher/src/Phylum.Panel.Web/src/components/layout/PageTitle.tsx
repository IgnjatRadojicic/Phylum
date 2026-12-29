import type { ReactNode } from 'react';

interface PageTitleProps {
	title: string;
	subtitle?: ReactNode;
	/** Buttons at the right. */
	children?: ReactNode;
}

export default function PageTitle({ title, subtitle, children }: PageTitleProps) {
	return (
		<div className="mb-[22px] flex flex-wrap items-center gap-3">
			<title>{`${title} - Phylum`}</title>
			<div className="mr-auto">
				<h1 className="font-title text-2xl">{title}</h1>
				<p className="text-quiet">{subtitle}</p>
			</div>
			{children}
		</div>
	);
}
