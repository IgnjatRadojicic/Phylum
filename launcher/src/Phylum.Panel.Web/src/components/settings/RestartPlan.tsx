import { useRestart } from '../../hooks/restarts/useRestart';
import { formatDateTime } from '../../utils/format';
import Button from '../ui/Button';
import CheckboxField from '../ui/CheckboxField';
import Form from '../ui/Form';
import FormError from '../ui/FormError';
import TextField from '../ui/TextField';
import SettingsSection from './SettingsSection';

interface RestartForm {
	isOn?: string;
	time: string;
	warns?: string;
}

/** In the host's own time: the browser knows where that is. */
const ZONE = Intl.DateTimeFormat().resolvedOptions().timeZone;

export default function RestartPlan() {
	const { restart, save, isSaving, isSaved, error } = useRestart();
	if (!restart) return <FormError error={error} />;
	const { plan, nextAt } = restart;
	return (
		<Form<RestartForm> onSubmit={form => save({ isOn: form.isOn !== undefined, time: form.time, warns: form.warns !== undefined, zone: ZONE })} className="mb-4">
			<SettingsSection title="Daily restart">
				<CheckboxField label="Restart each day" name="isOn" defaultChecked={plan.isOn} hint={nextAt ? `Next: ${formatDateTime(nextAt)}` : 'A server that is off stays off'} />
				<CheckboxField label="Tell the players before" name="warns" defaultChecked={plan.warns} hint="In the chat, 10, 5 and 1 minute before" />
				<TextField label="At" name="time" type="time" defaultValue={plan.time} hint={`Your time, ${ZONE}`} />
				<div className="flex items-center gap-4 self-center">
					<Button type="submit" disabled={isSaving}>Save the time</Button>
					{isSaved && !isSaving && <span role="status" className="text-quiet">Saved</span>}
				</div>
				<FormError error={error} />
			</SettingsSection>
		</Form>
	);
}
