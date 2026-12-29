import type { Genesis, HeroClass, ItemSlot } from '../models/catalogue/CatalogueDto';

/** The server refuses higher ones. The last levels of the game give items of about 250. */
export const HIGHEST_ITEM_LEVEL = 400;

export const GENESES: Genesis[] = ['Bio', 'Cyber', 'Necro', 'Plasma', 'Quantum'];

export const HERO_CLASSES: HeroClass[] = ['Ravager', 'Sentinel', 'Tempest'];

/** As the game's hero editor calls them. */
export const SLOT_LABELS: Record<ItemSlot, string> = { Weapon: 'Weapon', Offense: 'Offense', Defense: 'Defense', Utility: 'Utility', Grasper: 'Hands', Foot: 'Feet' };

/** By the number in a save. */
export const RARITY_LABELS = ['Basic', 'Uncommon', 'Rare', 'Epic', 'Unique', 'Rare unique', 'Epic unique'];

/** By the word that the order takes. A unique item cannot be basic. */
export const RARITIES = [
	{ value: 'basic', label: 'Basic', uniqueLabel: null },
	{ value: 'uncommon', label: 'Uncommon', uniqueLabel: 'Unique' },
	{ value: 'rare', label: 'Rare', uniqueLabel: 'Rare unique' },
	{ value: 'epic', label: 'Epic', uniqueLabel: 'Epic unique' },
];
