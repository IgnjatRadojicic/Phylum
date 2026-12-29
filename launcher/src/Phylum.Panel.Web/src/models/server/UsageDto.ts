/** One moment of the last hour, over all parts of the server. */
export interface UsageDto {
	at: string;
	processor: number;
	memory: number;
}
