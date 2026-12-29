import type { RuleDto } from '../../models/rules/RuleDto';
import type { SettingsAnswerDto, SettingsDto } from '../../models/settings/SettingsDto';

export interface ISettingsAPIService {
	getSettings(signal?: AbortSignal): Promise<SettingsAnswerDto>;
	getRules(signal?: AbortSignal): Promise<RuleDto[]>;
	/** What is wrong is in the answer, and then nothing has changed. */
	saveSettings(settings: SettingsDto): Promise<SettingsAnswerDto>;
}
