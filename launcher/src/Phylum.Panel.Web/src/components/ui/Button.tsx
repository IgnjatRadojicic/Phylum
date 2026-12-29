import type { ComponentProps } from 'react';

const VARIANTS = {
	secondary: 'border-edge bg-button text-ink enabled:hover:border-[#5b7788] enabled:hover:bg-raised',
	primary: 'border-accent bg-accent text-on-accent enabled:hover:border-accent-light enabled:hover:bg-accent-light',
	danger: 'border-[#6d4238] bg-button text-danger enabled:hover:bg-raised',
};

interface ButtonProps extends Omit<ComponentProps<'button'>, 'className'> {
	variant?: keyof typeof VARIANTS;
}

export default function Button({ variant = 'secondary', type = 'button', ...rest }: ButtonProps) {
	return <button type={type} {...rest} className={`min-h-[42px] min-w-24 rounded border px-5 font-semibold disabled:border-line disabled:bg-side disabled:text-faint ${VARIANTS[variant]}`} />;
}
