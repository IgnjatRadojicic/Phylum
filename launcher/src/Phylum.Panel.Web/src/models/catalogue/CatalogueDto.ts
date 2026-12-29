export type Genesis = 'Bio' | 'Cyber' | 'Necro' | 'Plasma' | 'Quantum';

export type HeroClass = 'Ravager' | 'Sentinel' | 'Tempest';

export type ItemSlot = 'Weapon' | 'Offense' | 'Defense' | 'Utility' | 'Grasper' | 'Foot';

export interface CatalogueHeroDto {
	/** The game's number for the hero, and of the picture. */
	noun: number;
	name: string;
	genesis: Genesis;
	class: HeroClass;
}

export interface CatalogueItemDto {
	id: number;
	name: string;
	slot: ItemSlot;
	/** Whose heroes can wear it. */
	genesis: Genesis[];
	classes: HeroClass[];
	/** The item levels that it comes at. */
	from: number;
	to: number;
	isUnique: boolean;
	picture: number;
}

/** All heroes and items of the game. */
export interface CatalogueDto {
	heroes: CatalogueHeroDto[];
	items: CatalogueItemDto[];
}
