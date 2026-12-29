import Button from '../ui/Button';
import Form from '../ui/Form';
import SelectField from '../ui/SelectField';
import TextField from '../ui/TextField';

const LENGTHS = [
	{ value: '1', label: 'A day' },
	{ value: '7', label: 'A week' },
	{ value: '30', label: 'A month' },
	{ value: 'forever', label: 'For ever' },
];

interface BanFormProps {
	onBan: (length: string, reason: string) => void;
	isPending: boolean;
}

export default function BanForm({ onBan, isPending }: BanFormProps) {
	return (
		<Form<{ length: string; reason: string }> onSubmit={({ length, reason }) => onBan(length, reason)} className="flex flex-wrap items-end gap-3">
			<div className="w-36"><SelectField label="Ban for" name="length" defaultValue="7" options={LENGTHS} /></div>
			<div className="min-w-52 flex-1"><TextField label="Reason, which they read" name="reason" required={false} maxLength={150} autoComplete="off" /></div>
			<Button type="submit" variant="danger" disabled={isPending}>Ban</Button>
		</Form>
	);
}
