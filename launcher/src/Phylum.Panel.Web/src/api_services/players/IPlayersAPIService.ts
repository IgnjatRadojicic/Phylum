import type { EarlierSaveDto, PlayersDto } from '../../models/players/PlayersDto';

export interface IPlayersAPIService {
	getPlayers(signal?: AbortSignal): Promise<PlayersDto>;
	getEarlierSaves(name: string, signal?: AbortSignal): Promise<EarlierSaveDto[]>;
}
