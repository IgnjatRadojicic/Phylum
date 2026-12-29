import { useEarlierSaves } from '../../hooks/players/useEarlierSaves';
import { formatDateTime } from '../../utils/format';
import TextButton from '../ui/TextButton';

interface EarlierSavesProps {
	name: string;
	/** By its time. The numbers move as soon as something new is kept. */
	onRestore: (taken: string) => void;
	isPending: boolean;
}

export default function EarlierSaves({ name, onRestore, isPending }: EarlierSavesProps) {
	const { data: saves } = useEarlierSaves(name);
	return (
		<div>
			<h3 className="mb-1.5 text-sm font-semibold">What they had before their last visits</h3>
			{saves?.length === 0 && <p className="text-sm text-quiet">Nothing is kept from before.</p>}
			<ul className="divide-y divide-line">
				{saves?.map(save => (
					<li key={save.taken} className="flex items-center gap-4 py-2 text-sm">
						<span className="w-40">{formatDateTime(save.taken)}</span>
						<span className="flex-1 text-quiet">Level {save.level}, {save.dna.toLocaleString('en')} DNA, {save.heroes} heroes, {save.levelsFinished} levels finished</span>
						<TextButton disabled={isPending} onClick={() => onRestore(save.taken)}>Give back</TextButton>
					</li>
				))}
			</ul>
		</div>
	);
}
