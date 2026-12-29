import type { EarlierSaveDto, PlayersDto } from '../../models/players/PlayersDto';

export interface IPlayersAPIService {
	/** @param search A part of the name, or empty. */
	getPlayers(search: string, signal?: AbortSignal): Promise<PlayersDto>;
	getEarlierSaves(name: string, signal?: AbortSignal): Promise<EarlierSaveDto[]>;
}
