import { apiGet } from '../../helpers/api';
import type { IPlayersAPIService } from './IPlayersAPIService';

export const PlayersAPIService: IPlayersAPIService = {
	getPlayers: ({ search, filter, sort, isDescending, page }, signal) =>
		apiGet(`/players?${new URLSearchParams({ search, filter, sort, descending: String(isDescending), page: String(page) })}`, signal),
	getPlayer: (name, signal) => apiGet(`/players/${encodeURIComponent(name)}`, signal),
	getBelongings: (name, signal) => apiGet(`/players/${encodeURIComponent(name)}/belongings`, signal),
	getEarlierSaves: (name, signal) => apiGet(`/players/${encodeURIComponent(name)}/earlier`, signal),
};
