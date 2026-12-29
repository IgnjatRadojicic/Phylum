import { useState } from 'react';
import { GENESES, HERO_CLASSES } from '../../constants/catalogue';
import { useAuth } from '../../hooks/auth/useAuth';
import type { Catalogue } from '../../hooks/catalogue/useCatalogue';
import { usePlayerCommand } from '../../hooks/players/usePlayerCommand';
import type { CatalogueHeroDto } from '../../models/catalogue/CatalogueDto';
import type { BelongingsDto } from '../../models/players/PlayersDto';
import { fitsSearch, withAll } from '../../utils/catalogue';
import Answer from '../ui/Answer';
import Button from '../ui/Button';
import ConfirmDialog from '../ui/ConfirmDialog';
import SelectField from '../ui/SelectField';
import TextField from '../ui/TextField';
import HeroCard from './HeroCard';

interface PlayerHeroesProps {
	name: string;
	belongings: BelongingsDto;
	catalogue: Catalogue;
}

const EVERY = { search: '', genesis: '', heroClass: '', owned: '' };

export default function PlayerHeroes({ name, belongings: { heroes, picks }, catalogue }: PlayerHeroesProps) {
	const { isAdmin } = useAuth();
	const { mutate, data, error, isPending } = usePlayerCommand();
	const [filter, setFilter] = useState(EVERY);
	const [locking, setLocking] = useState<CatalogueHeroDto | null>(null);
	const owned = new Map((heroes ?? []).map(hero => [hero.name, hero]));
	const shown = catalogue.heroes.filter(hero => fitsSearch(hero.name, filter.search) && (!filter.genesis || hero.genesis === filter.genesis) && (!filter.heroClass || hero.class === filter.heroClass)
		&& (!filter.owned || owned.has(hero.name) === (filter.owned === 'yes')));

	function change(hero: CatalogueHeroDto) {
		if (owned.has(hero.name)) setLocking(hero);
		else mutate(`unlock ${name}, ${hero.name}`);
	}

	function lock() {
		if (locking) mutate(`lock ${name}, ${locking.name}`);
		setLocking(null);
	}

	return (
		<div className="grid gap-4">
			<div className="flex flex-wrap items-center justify-between gap-3">
				<p className="text-quiet">{owned.size} of {catalogue.heroes.length} heroes, and {picks === 1 ? 'one more' : `${picks} more`} of their own choice</p>
				{isAdmin && <Button disabled={isPending} onClick={() => mutate(`grant ${name}, pick`)}>Grant a hero pick</Button>}
			</div>
			<Answer answer={data?.answer} error={error} />
			<div className="grid gap-3 min-[600px]:grid-cols-2 min-[900px]:grid-cols-4">
				<TextField label="Search" type="search" required={false} value={filter.search} onChange={event => setFilter({ ...filter, search: event.target.value })} />
				<SelectField label="Genesis" value={filter.genesis} options={withAll('All', GENESES)} onChange={event => setFilter({ ...filter, genesis: event.target.value })} />
				<SelectField label="Class" value={filter.heroClass} options={withAll('All', HERO_CLASSES)} onChange={event => setFilter({ ...filter, heroClass: event.target.value })} />
				<SelectField label="Show" value={filter.owned} options={[{ value: '', label: 'All' }, { value: 'yes', label: 'Unlocked' }, { value: 'no', label: 'Locked' }]}
					onChange={event => setFilter({ ...filter, owned: event.target.value })} />
			</div>
			<ul className="grid grid-cols-[repeat(auto-fill,minmax(150px,1fr))] gap-3">
				{shown.map(hero => <HeroCard key={hero.noun} hero={hero} isOwned={owned.has(hero.name)} isInSquad={owned.get(hero.name)?.isInSquad ?? false} onChange={isAdmin ? change : null} isPending={isPending} />)}
			</ul>
			{shown.length === 0 && <p className="text-quiet">No hero is like that.</p>}
			{locking && (
				<ConfirmDialog title={`Lock ${locking.name} for ${name}?`} confirmLabel="Lock" confirmVariant="danger" cancelLabel="Cancel" onConfirm={lock} onCancel={() => setLocking(null)}>
					What the hero wears goes back into the bag, but the look that {name} made is lost. They read in the chat that an admin locked the hero. If they are in a level, it happens afterwards.
				</ConfirmDialog>
			)}
		</div>
	);
}
