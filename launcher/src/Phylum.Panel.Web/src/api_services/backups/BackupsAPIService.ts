import { apiGet, apiPost } from '../../helpers/api';
import type { IBackupsAPIService } from './IBackupsAPIService';

export const BackupsAPIService: IBackupsAPIService = {
	getBackups: signal => apiGet('/backups', signal),
	makeBackup: () => apiPost('/backups'),
	goBackTo: name => apiPost(`/backups/${encodeURIComponent(name)}/restore`),
};
