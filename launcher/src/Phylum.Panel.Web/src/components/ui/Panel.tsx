import type { ReactNode } from 'react';

interface PanelProps {
	children: ReactNode;
	className?: string;
}

export default function Panel({ children, className = '' }: PanelProps) {
	return <section className={`rounded-md border border-line bg-side ${className}`}>{children}</section>;
}
