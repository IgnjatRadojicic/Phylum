import type { ComponentProps } from 'react';

interface SelectFieldProps extends Omit<ComponentProps<'select'>, 'className' | 'children'> {
	label: string;
	hint?: string;
	options: { value: string; label: string }[];
}

export default function SelectField({ label, hint, options, ...rest }: SelectFieldProps) {
	return (
		<label className="grid content-start gap-1.5 text-sm font-semibold">
			{label}
			<select {...rest} className="h-[42px] w-full rounded border border-edge bg-button px-3 text-[15px] font-normal">
				{options.map(option => <option key={option.value} value={option.value}>{option.label}</option>)}
			</select>
			{hint && <small className="text-sm font-normal text-quiet">{hint}</small>}
		</label>
	);
}
