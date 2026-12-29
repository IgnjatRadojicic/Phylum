/** One thing about the game that a host can change. */
export interface RuleDto {
	name: string;
	kind: 'Number' | 'Whole' | 'Switch' | 'Text';
	/** As in the game. */
	usual: string;
	least: number;
	most: number;
}

/** Only what was changed, by the rule's name. */
export type RuleValues = Record<string, string>;
