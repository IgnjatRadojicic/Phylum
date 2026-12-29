import type { ComponentProps } from 'react';

interface TextFieldProps extends Omit<ComponentProps<'input'>, 'className'> {
	label: string;
	hint?: string;
	/** For codes: wide letters that are all of one width. */
	isCode?: boolean;
}

export default function TextField({ label, hint, isCode = false, ...rest }: TextFieldProps) {
	return (
		<label className="grid content-start gap-1.5 text-sm font-semibold">
			{label}
			<input required {...rest} className={`h-[42px] w-full rounded border border-edge bg-button px-3.5 font-normal ${isCode ? 'font-mono text-lg tracking-[4px]' : 'text-[15px]'}`} />
			{hint && <small className="text-sm font-normal text-quiet">{hint}</small>}
		</label>
	);
}
