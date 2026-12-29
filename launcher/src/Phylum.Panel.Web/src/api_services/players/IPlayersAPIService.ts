import type { EarlierSaveDto, PlayerPageDto, PlayersDto, PlayersQuestion } from '../../models/players/PlayersDto';

export interface IPlayersAPIService {
	getPlayers(question: PlayersQuestion, signal?: AbortSignal): Promise<PlayersDto>;
	getPlayer(name: string, signal?: AbortSignal): Promise<PlayerPageDto>;
	getEarlierSaves(name: string, signal?: AbortSignal): Promise<EarlierSaveDto[]>;
}
