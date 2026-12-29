import type { ReactNode } from 'react';
import Panel from '../ui/Panel';
import PanelTitle from '../ui/PanelTitle';

export default function SettingsSection({ title, children }: { title: string; children: ReactNode }) {
	return (
		<Panel>
			<PanelTitle>{title}</PanelTitle>
			<div className="grid gap-x-6 gap-y-5 p-4 sm:grid-cols-2">{children}</div>
		</Panel>
	);
}
