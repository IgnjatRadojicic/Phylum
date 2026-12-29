import { useState } from 'react';
import { useEarlierSaves } from '../../hooks/players/useEarlierSaves';
import { usePlayerCommand } from '../../hooks/players/usePlayerCommand';
import type { EarlierSaveDto } from '../../models/players/PlayersDto';
import { formatDateTime, formatNumber } from '../../utils/format';
import ConfirmDialog from '../ui/ConfirmDialog';
import DataTable, { type Column } from '../ui/DataTable';
import TextButton from '../ui/TextButton';

export default function EarlierSaves({ name }: { name: string }) {
	const { data: saves = [] } = useEarlierSaves(name);
	const { mutate, data, error, isPending } = usePlayerCommand();
	const [chosen, setChosen] = useState<EarlierSaveDto | null>(null);
	const columns: Column<EarlierSaveDto>[] = [
		{ header: 'When', render: save => formatDateTime(save.taken) },
		{ header: 'Level', render: save => save.level },
		{ header: 'DNA', render: save => formatNumber(save.dna) },
		{ header: 'Heroes', render: save => save.heroes },
		{ header: 'Levels finished', render: save => save.levelsFinished },
		{ header: '', render: save => <div className="text-right"><TextButton disabled={isPending} onClick={() => setChosen(save)}>Give back</TextButton></div> },
	];

	function restore() {
		if (chosen) mutate(`restore ${name}, ${chosen.taken}`);  // By its time: the numbers move as soon as something new is kept
		setChosen(null);
	}

	return (
		<>
			<p className="mb-4 text-quiet">What they had before their last visits.</p>
			<DataTable columns={columns} rows={saves} rowKey={save => save.taken} empty="Nothing is kept from before." />
			{(error ?? data) && <p role="status" className={`mt-4 ${error ? 'text-warning' : 'text-quiet'}`}>{error?.message ?? data?.answer}</p>}
			{chosen && (
				<ConfirmDialog title={`Give ${name} back what they had?`} confirmLabel="Give back" confirmVariant="primary" cancelLabel="Cancel" onConfirm={restore} onCancel={() => setChosen(null)}>
					They get their progress of {formatDateTime(chosen.taken)}, with level {chosen.level} and {formatNumber(chosen.dna)} DNA. What they have now is kept in this list.
				</ConfirmDialog>
			)}
		</>
	);
}
