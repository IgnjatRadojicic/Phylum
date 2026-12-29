import type { RestartDto, RestartPlanDto } from '../../models/restarts/RestartDto';

export interface IRestartsAPIService {
	getRestart(signal?: AbortSignal): Promise<RestartDto>;
	saveRestart(plan: RestartPlanDto): Promise<RestartDto>;
}
