import type { RuleValues } from '../rules/RuleDto';

export type EntryKind = 'Whitelist' | 'Public';

export interface ChatSettingsDto {
	messagesAtOnce: number;
	secondsBetween: number;
	longestMessage: number;
	secondsUntilSameAgain: number;
	muteAfterRefused: number;
	muteMinutes: number;
	lobby: boolean;
	blockedWords: string[];
	invitesAtOnce: number;
	secondsBetweenInvites: number;
}

export interface SettingsDto {
	name: string;
	address: string | null;
	entry: EntryKind;
	guests: number;
	fleetNames: string[];
	heroEditsPerHour: number;
	picturesMegabytes: number;
	watchJumps: boolean;
	liveLog: boolean;
	backupEveryHours: number;
	backupsKept: number;
	chat: ChatSettingsDto;
	rules: RuleValues;
	/** By the number of the fleet. */
	fleetRules: Record<string, RuleValues>;
}

export interface SettingsAnswerDto {
	settings: SettingsDto;
	/** The server runs with others still. */
	needsRestart: boolean;
	/** Why nothing was changed. */
	problems: string[];
}
