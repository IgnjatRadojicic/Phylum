import Button from '../ui/Button';
import Form from '../ui/Form';
import SelectField from '../ui/SelectField';
import TextField from '../ui/TextField';

const LENGTHS = [
	{ value: '0', label: 'At once' },
	{ value: '10', label: 'After 10 minutes' },
	{ value: '60', label: 'After an hour' },
];

interface KickFormProps {
	onKick: (minutes: string, reason: string) => void;
	isReasonNeeded: boolean;
	isPending: boolean;
}

export default function KickForm({ onKick, isReasonNeeded, isPending }: KickFormProps) {
	return (
		<Form<{ minutes: string; reason: string }> onSubmit={({ minutes, reason }) => onKick(minutes, reason)} className="flex flex-wrap items-end gap-3">
			<div className="w-44"><SelectField label="They may come back" name="minutes" defaultValue="0" options={LENGTHS} /></div>
			<div className="min-w-52 flex-1"><TextField label="Reason, which they read" name="reason" required={isReasonNeeded} maxLength={150} autoComplete="off" /></div>
			<Button type="submit" variant="danger" disabled={isPending}>Kick</Button>
		</Form>
	);
}
