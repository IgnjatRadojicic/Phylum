import type { CommandAnswerDto } from '../../models/server/CommandDto';
import type { LogPartDto } from '../../models/server/LogDto';
import type { ServerAction, ServerStatusDto } from '../../models/server/ServerStatusDto';
import type { UsageDto } from '../../models/server/UsageDto';

export interface IServerAPIService {
	getStatus(signal?: AbortSignal): Promise<ServerStatusDto>;
	getUsage(signal?: AbortSignal): Promise<UsageDto[]>;
	/** @param after What "next" was in the last answer. Without it, the last lines come. */
	getLog(service: string, after?: string, signal?: AbortSignal): Promise<LogPartDto>;
	run(action: ServerAction): Promise<void>;
	command(command: string): Promise<CommandAnswerDto>;
}
