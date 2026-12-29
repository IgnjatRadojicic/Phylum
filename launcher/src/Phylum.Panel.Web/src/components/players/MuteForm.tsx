import Button from '../ui/Button';
import Form from '../ui/Form';
import TextField from '../ui/TextField';

interface MuteFormProps {
	onMute: (minutes: string) => void;
	isPending: boolean;
}

export default function MuteForm({ onMute, isPending }: MuteFormProps) {
	return (
		<Form<{ minutes: string }> onSubmit={({ minutes }) => onMute(minutes)} className="flex flex-wrap items-end gap-3">
			<div className="w-60"><TextField label="Mute in the chat, minutes" name="minutes" type="number" min={1} max={525600} defaultValue={60} /></div>
			<Button type="submit" disabled={isPending}>Mute</Button>
		</Form>
	);
}
