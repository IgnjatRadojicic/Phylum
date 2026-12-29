import Button from '../ui/Button';
import Form from '../ui/Form';
import TextField from '../ui/TextField';

interface MuteFormProps {
	onMute: (minutes: string, reason: string) => void;
	isPending: boolean;
}

export default function MuteForm({ onMute, isPending }: MuteFormProps) {
	return (
		<Form<{ minutes: string; reason: string }> onSubmit={({ minutes, reason }) => onMute(minutes, reason)} className="flex flex-wrap items-end gap-3">
			<div className="w-44"><TextField label="Minutes" name="minutes" type="number" min={1} max={525600} defaultValue={60} /></div>
			<div className="min-w-52 flex-1"><TextField label="Reason, only for the history" name="reason" required={false} maxLength={150} autoComplete="off" /></div>
			<Button type="submit" disabled={isPending}>Mute</Button>
		</Form>
	);
}
