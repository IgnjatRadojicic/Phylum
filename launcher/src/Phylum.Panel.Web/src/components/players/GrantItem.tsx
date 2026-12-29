import { useState } from 'react';
import { GENESES, HERO_CLASSES, HIGHEST_ITEM_LEVEL, RARITIES, SLOT_LABELS } from '../../constants/catalogue';
import type { CatalogueItemDto, Genesis, HeroClass } from '../../models/catalogue/CatalogueDto';
import { fitsSearch, withAll } from '../../utils/catalogue';
import Button from '../ui/Button';
import Form from '../ui/Form';
import Pager from '../ui/Pager';
import Panel from '../ui/Panel';
import SelectField from '../ui/SelectField';
import TextButton from '../ui/TextButton';
import TextField from '../ui/TextField';
import ItemLine from './ItemLine';

interface GrantItemProps {
	items: CatalogueItemDto[];
	onGrant: (item: CatalogueItemDto, level: string, rarity: string) => void;
	isPending: boolean;
}

const ON_A_PAGE = 12;
const EVERY = { search: '', slot: '', genesis: '', heroClass: '', kind: '' };

const describeWearers = ({ genesis, classes }: CatalogueItemDto) => [
	genesis.length === GENESES.length ? 'any genesis' : genesis.join(' or '),
	classes.length === HERO_CLASSES.length ? 'any class' : classes.join(' or '),
].join(', ');

/** Finds one of the game's 2,400 items, then asks for its level and rarity. What it gives besides, the game rolls as for any other. */
export default function GrantItem({ items, onGrant, isPending }: GrantItemProps) {
	const [filter, setFilter] = useState(EVERY);
	const [page, setPage] = useState(0);
	const [chosen, setChosen] = useState<CatalogueItemDto | null>(null);
	const found = items.filter(item => item.from <= Math.min(item.to, HIGHEST_ITEM_LEVEL) && fitsSearch(item.name, filter.search) && (!filter.slot || item.slot === filter.slot)
		&& (!filter.genesis || item.genesis.includes(filter.genesis as Genesis)) && (!filter.heroClass || item.classes.includes(filter.heroClass as HeroClass))
		&& (!filter.kind || item.isUnique === (filter.kind === 'unique')));

	function search(change: Partial<typeof EVERY>) {
		setFilter({ ...filter, ...change });
		setPage(0);
	}

	if (chosen) {
		const highest = Math.min(chosen.to, HIGHEST_ITEM_LEVEL);
		return (
			<Panel className="grid gap-4 p-4">
				<ul><ItemLine item={chosen} details={`${describeWearers(chosen)}${chosen.isUnique ? ', unique' : ''}`}><TextButton onClick={() => setChosen(null)}>Another one</TextButton></ItemLine></ul>
				<Form<{ level: string; rarity: string }> key={chosen.id} onSubmit={({ level, rarity }) => onGrant(chosen, level, rarity)} className="flex flex-wrap items-start gap-3">
					<div className="w-44"><TextField label="Item level" hint={`${chosen.from} to ${highest}`} name="level" type="number" min={chosen.from} max={highest} defaultValue={chosen.from} /></div>
					<div className="w-44">
						<SelectField label="Rarity" name="rarity" defaultValue="uncommon" options={RARITIES.flatMap(({ value, label, uniqueLabel }) => chosen.isUnique ? uniqueLabel ? { value, label: uniqueLabel } : [] : { value, label })} />
					</div>
					<div className="pt-[27px]"><Button type="submit" variant="primary" disabled={isPending}>Grant</Button></div>
				</Form>
			</Panel>
		);
	}
	return (
		<Panel className="grid gap-4 p-4">
			<div className="grid gap-3 min-[600px]:grid-cols-2 min-[1000px]:grid-cols-5">
				<TextField label="Search" type="search" required={false} value={filter.search} onChange={event => search({ search: event.target.value })} />
				<SelectField label="Slot" value={filter.slot} options={withAll('All', Object.keys(SLOT_LABELS), SLOT_LABELS)} onChange={event => search({ slot: event.target.value })} />
				<SelectField label="For the genesis" value={filter.genesis} options={withAll('All', GENESES)} onChange={event => search({ genesis: event.target.value })} />
				<SelectField label="For the class" value={filter.heroClass} options={withAll('All', HERO_CLASSES)} onChange={event => search({ heroClass: event.target.value })} />
				<SelectField label="Kind" value={filter.kind} options={[{ value: '', label: 'All' }, { value: 'usual', label: 'Ordinary' }, { value: 'unique', label: 'Unique' }]} onChange={event => search({ kind: event.target.value })} />
			</div>
			<ul className="grid gap-2 min-[760px]:grid-cols-2 min-[1000px]:grid-cols-3">
				{found.slice(page * ON_A_PAGE, (page + 1) * ON_A_PAGE).map(item => (
					<ItemLine key={item.id} item={item} details={`from level ${item.from}${item.isUnique ? ', unique' : ''}`}><TextButton onClick={() => setChosen(item)}>Grant</TextButton></ItemLine>
				))}
			</ul>
			{found.length === 0 && <p className="text-quiet">No item is like that.</p>}
			<Pager page={page} pageSize={ON_A_PAGE} total={found.length} onChange={setPage} />
		</Panel>
	);
}
