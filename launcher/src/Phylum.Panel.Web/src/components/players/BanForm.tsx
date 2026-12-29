import Button from '../ui/Button';
import Form from '../ui/Form';
import SelectField from '../ui/SelectField';
import TextField from '../ui/TextField';

const LENGTHS = [
	{ value: '1', label: 'A day' },
	{ value: '7', label: 'A week' },
	{ value: '30', label: '30 days' },
];

interface BanFormProps {
	onBan: (length: string, reason: string) => void;
	/** The server refuses it from anybody else. This only spares them the try. */
	canBanForEver: boolean;
	isReasonNeeded: boolean;
	isPending: boolean;
}

export default function BanForm({ onBan, canBanForEver, isReasonNeeded, isPending }: BanFormProps) {
	const lengths = canBanForEver ? [...LENGTHS, { value: 'forever', label: 'For ever' }] : LENGTHS;
	return (
		<Form<{ length: string; reason: string }> onSubmit={({ length, reason }) => onBan(length, reason)} className="flex flex-wrap items-end gap-3">
			<div className="w-44"><SelectField label="Ban for" name="length" defaultValue="7" options={lengths} /></div>
			<div className="min-w-52 flex-1"><TextField label="Reason, which they read" name="reason" required={isReasonNeeded} maxLength={150} autoComplete="off" /></div>
			<Button type="submit" variant="danger" disabled={isPending}>Ban</Button>
		</Form>
	);
}
