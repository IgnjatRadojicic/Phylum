export interface LogLineDto {
	at: string;
	text: string;
}

export interface LogPartDto {
	lines: LogLineDto[];
	/** To be given at the next question, for what has come since. */
	next: string;
}
