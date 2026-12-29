import type { BelongingsDto, EarlierSaveDto, PlayerPageDto, PlayersDto, PlayersQuestion } from '../../models/players/PlayersDto';

export interface IPlayersAPIService {
	getPlayers(question: PlayersQuestion, signal?: AbortSignal): Promise<PlayersDto>;
	getPlayer(name: string, signal?: AbortSignal): Promise<PlayerPageDto>;
	getBelongings(name: string, signal?: AbortSignal): Promise<BelongingsDto>;
	getEarlierSaves(name: string, signal?: AbortSignal): Promise<EarlierSaveDto[]>;
}
