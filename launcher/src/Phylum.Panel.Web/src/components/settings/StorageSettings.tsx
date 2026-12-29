import type { SettingsDto } from '../../models/settings/SettingsDto';
import CheckboxField from '../ui/CheckboxField';
import TextField from '../ui/TextField';
import SettingsSection from './SettingsSection';

export default function StorageSettings({ settings }: { settings: SettingsDto }) {
	return (
		<SettingsSection title="Backups, heroes and logs">
			<TextField label="Hours between backups" name="backupEveryHours" type="number" min={0.17} max={8760} step="any" defaultValue={settings.backupEveryHours} />
			<TextField label="Backups kept" name="backupsKept" type="number" min={1} defaultValue={settings.backupsKept} hint="The oldest is deleted when a new one comes" />
			<TextField label="Hero edits in an hour" name="heroEditsPerHour" type="number" min={0} max={1000} defaultValue={settings.heroEditsPerHour} hint="For each player. Each stores two pictures. 0 is no limit" />
			<TextField label="Megabytes for pictures of heroes" name="picturesMegabytes" type="number" min={100} max={1000000} defaultValue={settings.picturesMegabytes} hint="When it is used up, newly changed heroes get their original look" />
			<CheckboxField label="Write down when a hero is suddenly far away" name="watchJumps" defaultChecked={settings.watchJumps} hint="A changed game or a very bad line. Nothing is done about it" />
			<CheckboxField label="Write down everything in a level" name="liveLog" defaultChecked={settings.liveLog} hint="Only to look into a fault: several megabytes an hour for each level" />
		</SettingsSection>
	);
}
