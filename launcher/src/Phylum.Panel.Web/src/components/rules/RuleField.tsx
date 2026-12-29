import type { RuleDto } from '../../models/rules/RuleDto';
import SelectField from '../ui/SelectField';
import TextField from '../ui/TextField';

interface RuleFieldProps {
	rule: RuleDto;
	label: string;
	hint?: string;
	/** Empty: as it is without a word. */
	value: string;
	/** What counts then. */
	inherited: string;
	onChange: (value: string) => void;
}

const toWord = (value: string) => value === 'true' ? 'On' : 'Off';

export default function RuleField({ rule, label, hint, value, inherited, onChange }: RuleFieldProps) {
	if (rule.kind === 'Switch') {
		const options = [{ value: '', label: `As usual (${toWord(inherited)})` }, { value: 'true', label: 'On' }, { value: 'false', label: 'Off' }];
		return <SelectField label={label} hint={hint} options={options} value={value} onChange={event => onChange(event.target.value)} />;
	}
	if (rule.kind === 'Text') {
		return <TextField label={label} hint={hint} required={false} value={value} placeholder={inherited} maxLength={rule.most} onChange={event => onChange(event.target.value)} />;
	}
	return (
		<TextField label={label} hint={hint} required={false} type="number" min={rule.least} max={rule.most} step={rule.kind === 'Whole' ? 1 : 'any'}
			value={value} placeholder={inherited} onChange={event => onChange(event.target.value)} />
	);
}
