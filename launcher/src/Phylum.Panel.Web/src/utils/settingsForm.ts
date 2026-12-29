import type { EntryKind, SettingsDto } from '../models/settings/SettingsDto';

/** As the form gives it. A box that is not ticked is not in it. */
export interface SettingsForm {
	name: string;
	address: string;
	entry: EntryKind;
	guests: string;
	fleetNames: string;
	heroEditsPerHour: string;
	picturesMegabytes: string;
	watchJumps?: string;
	liveLog?: string;
	backupEveryHours: string;
	backupsKept: string;
	messagesAtOnce: string;
	secondsBetween: string;
	longestMessage: string;
	secondsUntilSameAgain: string;
	muteAfterRefused: string;
	muteMinutes: string;
	lobby?: string;
	blockedWords: string;
	invitesAtOnce: string;
	secondsBetweenInvites: string;
}

const toList = (text: string) => text.split(',').map(part => part.trim()).filter(Boolean);

export const fromList = (list: string[]) => list.join(', ');

/** What the form does not have stays as it is. */
export const toSettings = (form: SettingsForm, now: SettingsDto): SettingsDto => ({
	...now,
	name: form.name.trim(),
	address: form.address.trim() || null,
	entry: form.entry,
	guests: Number(form.guests),
	fleetNames: toList(form.fleetNames),
	heroEditsPerHour: Number(form.heroEditsPerHour),
	picturesMegabytes: Number(form.picturesMegabytes),
	watchJumps: form.watchJumps !== undefined,
	liveLog: form.liveLog !== undefined,
	backupEveryHours: Number(form.backupEveryHours),
	backupsKept: Number(form.backupsKept),
	chat: {
		messagesAtOnce: Number(form.messagesAtOnce),
		secondsBetween: Number(form.secondsBetween),
		longestMessage: Number(form.longestMessage),
		secondsUntilSameAgain: Number(form.secondsUntilSameAgain),
		muteAfterRefused: Number(form.muteAfterRefused),
		muteMinutes: Number(form.muteMinutes),
		lobby: form.lobby !== undefined,
		blockedWords: toList(form.blockedWords),
		invitesAtOnce: Number(form.invitesAtOnce),
		secondsBetweenInvites: Number(form.secondsBetweenInvites),
	},
});
