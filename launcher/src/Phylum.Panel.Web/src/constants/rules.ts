import type { RuleValues } from '../models/rules/RuleDto';

interface RuleText {
	name: string;
	label: string;
	hint?: string;
}

interface RuleGroup {
	title: string;
	rules: RuleText[];
	/** An account is made once, in whichever fleet somebody goes to first. */
	isForAllFleets?: boolean;
	/** Nothing about how a level plays, so a preset leaves it alone. */
	isApart?: boolean;
}

export const RULE_GROUPS: RuleGroup[] = [
	{
		title: 'Rewards',
		rules: [
			{ name: 'Experience', label: 'Experience', hint: '2 is twice as much' },
			{ name: 'Dna', label: 'DNA' },
			{ name: 'ItemChance', label: 'Chance of items' },
			{ name: 'CrystalChance', label: 'Chance of catalysts' },
			{ name: 'ItemRarity', label: 'Chance that an item is better', hint: 'Uncommon, rare and epic ones' },
			{ name: 'RunRewards', label: 'Chance of better rewards after a run' },
			{ name: 'DailyBonus', label: 'Better rewards once a day' },
		],
	},
	{
		title: 'Enemies',
		rules: [
			{ name: 'EnemyHealth', label: 'Health' },
			{ name: 'EnemyDamage', label: 'Damage', hint: 'And what they heal' },
			{ name: 'GroupSize', label: 'Size of groups', hint: '15 enemies at most in one' },
			{ name: 'Wanderers', label: 'How often a few wander about' },
			{ name: 'PartyStrength', label: 'How much stronger with more players', hint: '0: a party of four has it as easy as one player' },
		],
	},
	{
		title: 'Elites',
		rules: [
			{ name: 'Elites', label: 'How often' },
			{ name: 'EliteFirstLevel', label: 'From which level on', hint: '1 is 1-1, 5 is 2-1. 0 is as in the game: from 2-1, stronger kinds from 4-1' },
			{ name: 'EliteTraits', label: 'More special traits' },
		],
	},
	{
		title: 'Hordes',
		rules: [
			{ name: 'HordeWaves', label: 'More waves', hint: '-1 is one fewer' },
			{ name: 'HordeStrength', label: 'Strength of each wave' },
			{ name: 'HordePause', label: 'Seconds between waves' },
		],
	},
	{
		title: 'Help in a level',
		rules: [
			{ name: 'Orbs', label: 'How many health and power orbs' },
			{ name: 'OrbHealing', label: 'How much an orb gives' },
			{ name: 'Revivals', label: 'Orbs in a level that bring a hero back' },
			{ name: 'RevivalDelay', label: 'Seconds until such an orb can come' },
			{ name: 'RevivalKills', label: 'And enemies to defeat first' },
		],
	},
	{
		title: 'PvP',
		isApart: true,
		rules: [
			{ name: 'Pvp', label: 'PvP matches' },
			{ name: 'PvpBots', label: 'Bots as opponents' },
			{ name: 'PvpDna', label: 'DNA for a match' },
			{ name: 'PvpCountdown', label: 'Seconds before a round' },
			{ name: 'PvpRest', label: 'Seconds after a round' },
		],
	},
	{
		title: 'New players',
		isApart: true,
		isForAllFleets: true,
		rules: [
			{ name: 'SkipTutorial', label: 'Skip the tutorial', hint: 'They get what it is worth' },
			{ name: 'StartDna', label: 'DNA to begin with' },
			{ name: 'EverythingUnlocked', label: 'Everything unlocked from the start', hint: 'All heroes, level 100 and 10 million DNA. It cannot be taken back from those who have it' },
		],
	},
	{
		title: 'Chat',
		isApart: true,
		rules: [{ name: 'Welcome', label: 'Welcome message', hint: 'Everybody reads it once when they arrive' }],
	},
];

const APART = new Set(RULE_GROUPS.filter(group => group.isApart).flatMap(group => group.rules.map(rule => rule.name)));

/** A preset in place of what is there, but for what has nothing to do with it. */
export const applyPreset = (now: RuleValues, preset: RuleValues): RuleValues => ({ ...Object.fromEntries(Object.entries(now).filter(([name]) => APART.has(name))), ...preset });

export const RULE_PRESETS: { name: string; values: RuleValues }[] = [
	{ name: 'Original', values: {} },
	{ name: 'Relaxed', values: { EnemyHealth: '0.75', EnemyDamage: '0.6', Orbs: '1.5', Revivals: '6', RevivalDelay: '10', RevivalKills: '5' } },
	{ name: 'Hard', values: { EnemyHealth: '1.5', EnemyDamage: '1.5', Elites: '2', HordeWaves: '1', HordeStrength: '1.25', Orbs: '0.75', Revivals: '1', Experience: '1.5', Dna: '1.5', ItemRarity: '1.5' } },
];
