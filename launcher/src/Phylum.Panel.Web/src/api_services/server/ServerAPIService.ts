import { apiGet, apiPost } from '../../helpers/api';
import type { IServerAPIService } from './IServerAPIService';

export const ServerAPIService: IServerAPIService = {
	getStatus: signal => apiGet('/server', signal),
	getUsage: signal => apiGet('/server/hour', signal),
	getLog: (service, after = '', signal) => apiGet(`/server/log/${encodeURIComponent(service)}?after=${encodeURIComponent(after)}`, signal),
	run: action => apiPost(`/server/${action}`),
	command: command => apiPost('/server/command', { command }),
};
