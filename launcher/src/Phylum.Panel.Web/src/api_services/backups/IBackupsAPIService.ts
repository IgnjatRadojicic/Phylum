import type { BackupsDto } from '../../models/backups/BackupsDto';

export interface IBackupsAPIService {
	getBackups(signal?: AbortSignal): Promise<BackupsDto>;
	makeBackup(): Promise<BackupsDto>;
	/** The server restarts, and is then as it was in this one. */
	goBackTo(name: string): Promise<void>;
}
