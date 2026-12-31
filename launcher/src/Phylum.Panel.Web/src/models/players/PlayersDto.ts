export interface PlayerDto {
	name: string;
	/** Where they are right now. Null: not here. */
	fleet: string | null;
	isAllowed: boolean;
	lastSeenAt: string;
	isBanned: boolean;
	/** Null for ever, if they are banned. */
	bannedUntil: string | null;
	banReason: string | null;
	mutedUntil: string | null;
	/** They were sent home, and cannot come back before. */
	awayUntil: string | null;
	/** Null: they have no save yet. */
	level: number | null;
	/** In levels. */
	playedSeconds: number;
	/** Here at all. */
	onlineSeconds: number;
	/** The first one of their squad. Null: they have none yet. */
	hero: string | null;
}

export interface WaitingDto {
	number: number;
	name: string;
	askedAt: string;
	/** Tells two of the same name apart. */
	keyStart: string;
	isKnown: boolean;
}

export type PlayerFilter = 'All' | 'Here' | 'Banned' | 'Muted' | 'Kicked';

export type PlayerSort = 'LastSeen' | 'Name' | 'Level' | 'Played' | 'Online';

/** Which players the server should look for. It can have far more than fit on a page. */
export interface PlayersQuestion {
	/** A part of the name, or empty. */
	search: string;
	filter: PlayerFilter;
	sort: PlayerSort;
	isDescending: boolean;
	/** Beginning with 0. */
	page: number;
}

export interface PlayersDto {
	/** Only those who are allowed may join. */
	isWhitelist: boolean;
	counts: { all: number; here: number; waiting: number; banned: number; muted: number; kicked: number };
	/** How many fit the question. The list has one page of them. */
	found: number;
	players: PlayerDto[];
	waiting: WaitingDto[];
}

export interface PlayerNumbersDto {
	level: number;
	experience: number;
	dna: number;
	heroes: number;
	levelsFinished: number;
	seconds: number;
	deaths: number;
	minions: number;
	lieutenants: number;
	bosses: number;
	damageDealt: number;
	damageTaken: number;
	healing: number;
	pvpSeconds: number;
	wins: number;
	losses: number;
	playerKills: number;
	pvpDeaths: number;
}

export type HistoryKind = 'Kicked' | 'Muted' | 'Unmuted' | 'Banned' | 'Unbanned' | 'Allowed' | 'TakenOff' | 'Restored' | 'NewCode' | 'Note' | 'Unlocked' | 'Locked' | 'Granted' | 'Taken';

export interface HistoryDto {
	at: string;
	kind: HistoryKind;
	by: string;
	text: string | null;
	until: string | null;
}

export interface VisitDto {
	fleet: string;
	from: string;
	/** When they were last seen, if they are still here. */
	until: string;
}

export interface PlayerPageDto {
	isWhitelist: boolean;
	player: PlayerDto;
	createdAt: string;
	numbers: PlayerNumbersDto | null;
	history: HistoryDto[];
	/** Null: only admins see them. */
	visits: VisitDto[] | null;
}

/** What somebody had before one of their last visits. */
export interface EarlierSaveDto {
	number: number;
	taken: string;
	level: number;
	dna: number;
	heroes: number;
	levelsFinished: number;
}

export interface OwnedItemDto {
	/** Which of the player's items it is. */
	number: number;
	/** What it is, as in the catalogue. */
	part: number;
	/** Its first name, for a unique item that goes by it. */
	suffix: number;
	level: number;
	rarity: number;
	/** Null: it lies in the bag. */
	wornBy: string | null;
}

export type ChangeKind = 'GiveHero' | 'TakeHero' | 'GiveHeroPick' | 'GiveItem' | 'TakeItem' | 'GiveNamedItem';

/** Something that an admin gave or took, or wanted to. */
export interface ChangeDto {
	id: number;
	name: string;
	kind: ChangeKind;
	by: string;
	askedAt: string;
	state: 'Waiting' | 'Done' | 'Refused' | 'Withdrawn';
	/** Why it was refused. */
	problem: string | null;
}

export interface BelongingsDto {
	/** Null: they have no save yet. */
	heroes: { name: string; isInSquad: boolean }[] | null;
	/** How many heroes they may still choose. */
	picks: number;
	/** How many items the bag holds. */
	room: number;
	items: OwnedItemDto[];
	changes: ChangeDto[];
}
