import { useState } from 'react';
import { HIGHEST_ITEM_LEVEL, RARITIES } from '../../constants/catalogue';
import type { CatalogueNameDto } from '../../models/catalogue/CatalogueDto';
import Button from '../ui/Button';
import Form from '../ui/Form';
import Panel from '../ui/Panel';
import SelectField from '../ui/SelectField';
import TextField from '../ui/TextField';

interface GrantNamedProps {
	names: CatalogueNameDto[];
	onGrant: (suffix: number, level: string, rarity: string) => void;
	isPending: boolean;
}

/** The unique items that change one hero's ability. The server picks the part below the name. */
export default function GrantNamed({ names, onGrant, isPending }: GrantNamedProps) {
	const sorted = names.toSorted((one, other) => one.hero.localeCompare(other.hero) || one.suffix - other.suffix);
	const [suffix, setSuffix] = useState(sorted[0]?.suffix);
	const chosen = sorted.find(one => one.suffix === suffix);
	if (!chosen) return null;
	return (
		<Panel className="grid gap-3 p-4">
			<Form<{ level: string; rarity: string }> key={chosen.suffix} onSubmit={({ level, rarity }) => onGrant(chosen.suffix, level, rarity)} className="flex flex-wrap items-start gap-3">
				<div className="w-72">
					<SelectField label="A new unique item" value={String(chosen.suffix)} onChange={event => setSuffix(Number(event.target.value))}
						options={sorted.map(one => ({ value: String(one.suffix), label: `${one.hero}: ${one.name}` }))} />
				</div>
				<div className="w-44"><TextField label="Item level" hint={`${chosen.from} to ${HIGHEST_ITEM_LEVEL}`} name="level" type="number" min={chosen.from} max={HIGHEST_ITEM_LEVEL} defaultValue={chosen.from} /></div>
				<div className="w-44"><SelectField label="Rarity" name="rarity" defaultValue="uncommon" options={RARITIES.flatMap(({ value, uniqueLabel }) => uniqueLabel ? { value, label: uniqueLabel } : [])} /></div>
				<div className="pt-[27px]"><Button type="submit" variant="primary" disabled={isPending}>Grant</Button></div>
			</Form>
			<p className="text-sm text-quiet">Their game shows its name only if "New items" is on in the settings of their launcher.</p>
		</Panel>
	);
}
