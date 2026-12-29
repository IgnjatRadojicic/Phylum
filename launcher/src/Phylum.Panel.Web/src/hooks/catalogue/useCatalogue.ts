import { useQuery } from '@tanstack/react-query';
import { CatalogueAPIService } from '../../api_services/catalogue/CatalogueAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';
import type { CatalogueDto, CatalogueHeroDto, CatalogueItemDto } from '../../models/catalogue/CatalogueDto';

export interface Catalogue extends CatalogueDto {
	heroOf: ReadonlyMap<string, CatalogueHeroDto>;
	itemOf: ReadonlyMap<number, CatalogueItemDto>;
}

const withIndex = (catalogue: CatalogueDto): Catalogue => ({
	...catalogue,
	heroOf: new Map(catalogue.heroes.map(hero => [hero.name, hero])),
	itemOf: new Map(catalogue.items.map(item => [item.id, item])),
});

/** It never changes while the page is open. A server without the game's pictures has none. */
export const useCatalogue = () => useQuery({
	queryKey: QUERY_KEYS.CATALOGUE,
	queryFn: ({ signal }) => CatalogueAPIService.getCatalogue(signal),
	select: withIndex,
	staleTime: Infinity,
	retry: false,
});
