import type { ChatSettingsDto } from '../../models/settings/SettingsDto';
import { fromList } from '../../utils/settingsForm';
import CheckboxField from '../ui/CheckboxField';
import TextField from '../ui/TextField';
import SettingsSection from './SettingsSection';

export default function ChatSettings({ chat }: { chat: ChatSettingsDto }) {
	return (
		<SettingsSection title="Chat">
			<div className="sm:col-span-2"><CheckboxField label="Everybody in a fleet can talk to each other" name="lobby" defaultChecked={chat.lobby} hint="Parties and matches always can" /></div>
			<TextField label="Messages at once" name="messagesAtOnce" type="number" min={0} max={1000} defaultValue={chat.messagesAtOnce} hint="So many quickly. 0 is no limit" />
			<TextField label="Then one each so many seconds" name="secondsBetween" type="number" min={0} step="any" defaultValue={chat.secondsBetween} />
			<TextField label="Longest message" name="longestMessage" type="number" min={1} max={512} defaultValue={chat.longestMessage} hint="In letters, 512 at most" />
			<TextField label="Seconds until the same words again" name="secondsUntilSameAgain" type="number" min={0} step="any" defaultValue={chat.secondsUntilSameAgain} />
			<TextField label="Mute after so many refused messages" name="muteAfterRefused" type="number" min={0} max={1000} defaultValue={chat.muteAfterRefused} hint="Within a minute. 0 is never" />
			<TextField label="Muted for so many minutes" name="muteMinutes" type="number" min={0} step="any" defaultValue={chat.muteMinutes} />
			<TextField label="Invites at once" name="invitesAtOnce" type="number" min={0} max={1000} defaultValue={chat.invitesAtOnce} hint="To a party. 0 is no limit" />
			<TextField label="Then one invite each so many seconds" name="secondsBetweenInvites" type="number" min={0} step="any" defaultValue={chat.secondsBetweenInvites} />
			<div className="sm:col-span-2"><TextField label="Blocked words" name="blockedWords" defaultValue={fromList(chat.blockedWords)} required={false} hint="With commas between them. Whole words, in any case" /></div>
		</SettingsSection>
	);
}
