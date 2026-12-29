import { apiGet, apiPut } from '../../helpers/api';
import type { IFleetsAPIService } from './IFleetsAPIService';

export const FleetsAPIService: IFleetsAPIService = {
	getFleets: signal => apiGet('/fleets', signal),
	setFleets: count => apiPut('/fleets', { count }),
};
