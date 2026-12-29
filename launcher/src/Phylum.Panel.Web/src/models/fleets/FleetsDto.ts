export interface FleetsDto {
	/** So many there can be. */
	prepared: number;
	running: number;
	/** So many run after the next restart. */
	wanted: number;
	/** What one of them may take at most, in bytes. 0: nobody can tell. */
	memoryEach: number;
}
