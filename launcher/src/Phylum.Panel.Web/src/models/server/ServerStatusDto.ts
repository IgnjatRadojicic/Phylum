export type ServerAction = 'Start' | 'Stop' | 'Restart';

export interface ServiceStatusDto {
	/** "door", "fleet-1" and so on. */
	name: string;
	isRunning: boolean;
	since: string | null;
	/** In percent of one processor. */
	processor: number;
	memory: number;
	memoryLimit: number;
}

export interface ServerStatusDto {
	services: ServiceStatusDto[];
	/** What was asked for last and is not finished yet. */
	doing: ServerAction | null;
	problem: string | null;
}
