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
}

export interface WaitingDto {
	number: number;
	name: string;
	askedAt: string;
	/** Tells two of the same name apart. */
	keyStart: string;
	isKnown: boolean;
}

export interface PlayersDto {
	/** Only those who are allowed may join. */
	isWhitelist: boolean;
	/** How many have an account. The list has no more than fit on a page, those who are here first. */
	total: number;
	here: number;
	players: PlayerDto[];
	waiting: WaitingDto[];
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
