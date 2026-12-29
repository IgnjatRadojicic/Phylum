export interface BackupDto {
	name: string;
	at: string;
	bytes: number;
	/** Whose progress is in it. Null: it is damaged. */
	players: number | null;
}

export interface BackupsDto {
	/** One is being made right now. */
	isBusy: boolean;
	/** Not if the accounts are in a database of their own. */
	canGoBack: boolean;
	everyHours: number;
	kept: number;
	/** The newest first. */
	packs: BackupDto[];
	/** How it went when somebody last went back to one. No problem: it worked. All from before is in the folder "aside". */
	last: { name: string; at: string; problem: string | null; aside: string | null } | null;
}
