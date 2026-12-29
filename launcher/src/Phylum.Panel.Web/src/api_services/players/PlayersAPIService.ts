import { apiGet } from '../../helpers/api';
import type { IPlayersAPIService } from './IPlayersAPIService';

export const PlayersAPIService: IPlayersAPIService = {
	getPlayers: signal => apiGet('/players', signal),
	getEarlierSaves: (name, signal) => apiGet(`/players/${encodeURIComponent(name)}/earlier`, signal),
};
