import type { ReactNode } from 'react';
import { SLOT_LABELS } from '../../constants/catalogue';
import type { CatalogueItemDto } from '../../models/catalogue/CatalogueDto';
import { itemPicture } from '../../utils/catalogue';
import GamePicture from '../ui/GamePicture';

interface ItemLineProps {
	/** Undefined: the server's catalogue does not have it. */
	item: CatalogueItemDto | undefined;
	/** Before the name, for a unique item that goes by it. */
	firstName?: string;
	/** Behind the slot. */
	details: string;
	children?: ReactNode;
}

export default function ItemLine({ item, firstName, details, children }: ItemLineProps) {
	return (
		<li className="flex items-center gap-3 rounded-md border border-line bg-side px-3 py-2">
			<GamePicture src={item && itemPicture(item.picture)} size={48} hasGround />
			<div className="min-w-0 flex-1">
				<b className="block truncate font-semibold">{[firstName, item?.name ?? 'Unknown item'].filter(Boolean).join(' ')}</b>
				<span className="block truncate text-sm text-quiet">{[item && SLOT_LABELS[item.slot], details].filter(Boolean).join(', ')}</span>
			</div>
			{children}
		</li>
	);
}
