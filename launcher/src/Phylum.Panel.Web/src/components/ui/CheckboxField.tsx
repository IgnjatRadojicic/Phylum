import type { ComponentProps } from 'react';

interface CheckboxFieldProps extends Omit<ComponentProps<'input'>, 'className' | 'type'> {
	label: string;
	hint?: string;
}

export default function CheckboxField({ label, hint, ...rest }: CheckboxFieldProps) {
	return (
		<label className="flex items-start gap-3 text-sm font-semibold">
			<input type="checkbox" {...rest} className="mt-0.5 size-[18px] accent-accent" />
			<span>{label}{hint && <small className="block text-sm font-normal text-quiet">{hint}</small>}</span>
		</label>
	);
}
