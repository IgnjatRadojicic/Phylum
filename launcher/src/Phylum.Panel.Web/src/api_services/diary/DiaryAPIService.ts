import { apiGet } from '../../helpers/api';
import type { IDiaryAPIService } from './IDiaryAPIService';

export const DiaryAPIService: IDiaryAPIService = {
	getEntries: signal => apiGet('/diary', signal),
};
