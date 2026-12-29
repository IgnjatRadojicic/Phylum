import type { FleetsDto } from '../../models/fleets/FleetsDto';

export interface IFleetsAPIService {
	getFleets(signal?: AbortSignal): Promise<FleetsDto>;
	setFleets(count: number): Promise<FleetsDto>;
}
