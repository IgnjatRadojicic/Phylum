import { useState } from 'react';
import { RARITY_LABELS } from '../../constants/catalogue';
import { useAuth } from '../../hooks/auth/useAuth';
import type { Catalogue } from '../../hooks/catalogue/useCatalogue';
import { usePlayerCommand } from '../../hooks/players/usePlayerCommand';
import type { BelongingsDto, OwnedItemDto } from '../../models/players/PlayersDto';
import { fitsSearch } from '../../utils/catalogue';
import Answer from '../ui/Answer';
import Button from '../ui/Button';
import ConfirmDialog from '../ui/ConfirmDialog';
import Pager from '../ui/Pager';
import TextButton from '../ui/TextButton';
import TextField from '../ui/TextField';
import GrantItem from './GrantItem';
import GrantNamed from './GrantNamed';
import ItemLine from './ItemLine';

interface PlayerItemsProps {
	name: string;
	belongings: BelongingsDto;
	catalogue: Catalogue;
}

const ON_A_PAGE = 24;

export default function PlayerItems({ name, belongings: { items, room }, catalogue }: PlayerItemsProps) {
	const { isAdmin } = useAuth();
	const { mutate, data, error, isPending } = usePlayerCommand();
	const [isGranting, setIsGranting] = useState(false);
	const [taking, setTaking] = useState<OwnedItemDto | null>(null);
	const [search, setSearch] = useState('');
	const [page, setPage] = useState(0);
	const firstNameOf = (item: OwnedItemDto) => catalogue.names?.find(one => one.suffix === item.suffix)?.name;
	const nameOf = (item: OwnedItemDto) => [firstNameOf(item), catalogue.itemOf.get(item.part)?.name ?? 'Unknown item'].filter(Boolean).join(' ');
	const found = items.filter(item => fitsSearch(`${nameOf(item)} ${item.wornBy ?? ''} ${RARITY_LABELS[item.rarity] ?? ''}`, search)).toSorted((one, other) => other.number - one.number);
	// The list can get shorter while somebody is on its last page
	const shownPage = Math.min(page, Math.max(0, Math.ceil(found.length / ON_A_PAGE) - 1));

	function take() {
		if (taking) mutate(`take ${name}, item ${taking.number}`);
		setTaking(null);
	}

	return (
		<div className="grid gap-4">
			<div className="flex flex-wrap items-center justify-between gap-3">
				<p className="text-quiet">{items.filter(item => item.wornBy === null).length} of {room} places in the bag are taken, and heroes wear {items.filter(item => item.wornBy !== null).length} items</p>
				{isAdmin && <Button aria-expanded={isGranting} onClick={() => setIsGranting(!isGranting)}>{isGranting ? 'Close' : 'Grant an item'}</Button>}
			</div>
			<Answer answer={data?.answer} error={error} />
			{isGranting && catalogue.names && <GrantNamed names={catalogue.names} onGrant={(suffix, level, rarity) => mutate(`grant ${name}, named ${suffix} ${level} ${rarity}`)} isPending={isPending} />}
			{isGranting && <GrantItem items={catalogue.items} onGrant={(item, level, rarity) => mutate(`grant ${name}, item ${item.id} ${level} ${rarity}`)} isPending={isPending} />}
			<div className="max-w-sm"><TextField label="Search their items" hint="By name, rarity or hero" type="search" required={false} value={search} onChange={event => { setSearch(event.target.value); setPage(0); }} /></div>
			<ul className="grid gap-2 min-[760px]:grid-cols-2 min-[1000px]:grid-cols-3">
				{found.slice(shownPage * ON_A_PAGE, (shownPage + 1) * ON_A_PAGE).map(item => (
					<ItemLine key={item.number} item={catalogue.itemOf.get(item.part)} firstName={firstNameOf(item)} details={[`level ${item.level}`, RARITY_LABELS[item.rarity]?.toLowerCase(), item.wornBy && `worn by ${item.wornBy}`].filter(Boolean).join(', ')}>
						{isAdmin && item.wornBy === null && <TextButton disabled={isPending} onClick={() => setTaking(item)}>Take</TextButton>}
					</ItemLine>
				))}
			</ul>
			{found.length === 0 && <p className="text-quiet">{items.length === 0 ? 'They have no items.' : 'None of their items is like that.'}</p>}
			<Pager page={shownPage} pageSize={ON_A_PAGE} total={found.length} onChange={setPage} />
			{taking && (
				<ConfirmDialog title={`Take ${nameOf(taking)} from ${name}?`} confirmLabel="Take" confirmVariant="danger" cancelLabel="Cancel" onConfirm={take} onCancel={() => setTaking(null)}>
					They get no DNA for it, and read in the chat that an admin took it. The same item with the same values cannot be granted again, only what they had before as a whole.
				</ConfirmDialog>
			)}
		</div>
	);
}
