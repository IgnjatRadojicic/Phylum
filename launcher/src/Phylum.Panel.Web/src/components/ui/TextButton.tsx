import type { ComponentProps } from 'react';

/** For what is there but not the main thing. */
export default function TextButton(props: Omit<ComponentProps<'button'>, 'className' | 'type'>) {
	return <button type="button" {...props} className="text-sm font-semibold whitespace-nowrap text-accent-text hover:text-[#b4cc80]" />;
}
