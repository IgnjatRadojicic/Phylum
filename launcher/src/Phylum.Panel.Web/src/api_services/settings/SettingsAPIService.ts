import { apiGet, apiPut } from '../../helpers/api';
import type { ISettingsAPIService } from './ISettingsAPIService';

export const SettingsAPIService: ISettingsAPIService = {
	getSettings: signal => apiGet('/settings', signal),
	getRules: signal => apiGet('/settings/rules', signal),
	saveSettings: settings => apiPut('/settings', settings),
};
