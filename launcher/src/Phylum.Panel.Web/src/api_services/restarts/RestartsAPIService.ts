import { apiGet, apiPut } from '../../helpers/api';
import type { IRestartsAPIService } from './IRestartsAPIService';

export const RestartsAPIService: IRestartsAPIService = {
	getRestart: signal => apiGet('/restarts', signal),
	saveRestart: plan => apiPut('/restarts', plan),
};
