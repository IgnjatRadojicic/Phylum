import { apiGet } from '../../helpers/api';
import type { ICatalogueAPIService } from './ICatalogueAPIService';

export const CatalogueAPIService: ICatalogueAPIService = {
	getCatalogue: signal => apiGet('/catalogue', signal),
};
