import { apiGet } from '../../helpers/api';
import type { IPlayersAPIService } from './IPlayersAPIService';

export const PlayersAPIService: IPlayersAPIService = {
	getPlayers: (search, signal) => apiGet(`/players?search=${encodeURIComponent(search)}`, signal),
	getEarlierSaves: (name, signal) => apiGet(`/players/${encodeURIComponent(name)}/earlier`, signal),
};
