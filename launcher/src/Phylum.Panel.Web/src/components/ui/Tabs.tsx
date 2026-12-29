interface TabsProps {
	tabs: { id: string; label: string }[];
	activeId: string;
	onSelect: (id: string) => void;
}

export default function Tabs({ tabs, activeId, onSelect }: TabsProps) {
	return (
		<div role="tablist" className="flex gap-0.5 overflow-x-auto border-b border-line px-2">
			{tabs.map(({ id, label }) => (
				<button key={id} type="button" role="tab" aria-selected={id === activeId} onClick={() => onSelect(id)}
					className="h-[42px] shrink-0 border-b-2 border-transparent px-3 text-sm font-semibold text-quiet aria-selected:border-accent aria-selected:text-ink">{label}</button>
			))}
		</div>
	);
}
