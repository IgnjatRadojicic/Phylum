import type { SettingsDto } from '../../models/settings/SettingsDto';
import { fromList } from '../../utils/settingsForm';
import SelectField from '../ui/SelectField';
import TextField from '../ui/TextField';
import SettingsSection from './SettingsSection';

const ENTRY_OPTIONS = [
	{ value: 'Whitelist', label: 'Only players you allow, or who bring a code' },
	{ value: 'Public', label: 'Everybody who has the address' },
];

export default function GeneralSettings({ settings }: { settings: SettingsDto }) {
	return (
		<SettingsSection title="Server">
			<TextField label="Name" name="name" defaultValue={settings.name} hint="What players see" maxLength={20} />
			<TextField label="Address" name="address" defaultValue={settings.address ?? ''} required={false} placeholder="play.example.com" hint="What players put in to join. Without it, the server uses the address that the internet sees" />
			<SelectField label="Who may join" name="entry" defaultValue={settings.entry} options={ENTRY_OPTIONS} />
			<TextField label="Players in each fleet" name="guests" type="number" min={1} max={16} defaultValue={settings.guests} hint="16 at most. For more players, start more fleets" />
			<TextField label="Names of the fleets" name="fleetNames" defaultValue={fromList(settings.fleetNames)} required={false} placeholder="Alpha, Omega" hint="With commas between them. The others are called Fleet 3 and so on" />
		</SettingsSection>
	);
}
