import type { CatalogueDto } from '../../models/catalogue/CatalogueDto';

export interface ICatalogueAPIService {
	getCatalogue(signal?: AbortSignal): Promise<CatalogueDto>;
}
