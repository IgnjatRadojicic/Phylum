import { useEffect, useRef, type ComponentProps, type FormEvent, type ReactNode } from 'react';

const looks = {
	plain: 'border-edge bg-button text-ink enabled:hover:border-[#5b7788] enabled:hover:bg-raised',
	primary: 'border-accent bg-accent text-on-accent enabled:hover:border-accent-light enabled:hover:bg-accent-light',
	stop: 'border-[#6d4238] bg-button text-danger enabled:hover:bg-raised',
};

export function Button({ look = 'plain', type = 'button', ...rest }: Omit<ComponentProps<'button'>, 'className'> & { look?: keyof typeof looks }) {
	return <button type={type} {...rest} className={`min-h-[42px] min-w-24 rounded border px-5 font-semibold disabled:border-line disabled:bg-side disabled:text-faint ${looks[look]}`} />;
}

export function LinkButton(props: Omit<ComponentProps<'button'>, 'className' | 'type'>) {
	return <button type="button" {...props} className="text-sm font-semibold whitespace-nowrap text-accent-text hover:text-[#b4cc80]" />;
}

export const Box = ({ children, className = '' }: { children: ReactNode; className?: string }) =>
	<section className={`rounded-md border border-line bg-side ${className}`}>{children}</section>;

export const Title = ({ children, about }: { children: ReactNode; about?: ReactNode }) =>
	<div className="mr-auto"><h1 className="font-title text-2xl">{children}</h1><p className="text-quiet">{about}</p></div>;

/** A page with one form, for all that comes before signing in. */
export const Narrow = ({ title, about, children }: { title: string; about: ReactNode; children?: ReactNode }) => (
	<main className="mx-auto max-w-[460px] px-6 pt-12 pb-16">
		<h1 className="mb-2 font-title text-[22px]">{title}</h1>
		<div className="mb-5 text-quiet">{about}</div>
		{children}
	</main>
);

/** Gives what was typed in, by the names of the fields. */
export function Form({ onSend, children }: { onSend: (fields: Record<string, string>) => void; children: ReactNode }) {
	const send = (event: FormEvent<HTMLFormElement>) => {
		event.preventDefault();
		onSend(Object.fromEntries([...new FormData(event.currentTarget)].map(([name, value]) => [name, String(value)])));
	};
	return <Box><form onSubmit={send} className="grid gap-4 px-6 py-[22px]">{children}</form></Box>;
}

export const Field = ({ label, hint, isCode, ...rest }: Omit<ComponentProps<'input'>, 'className'> & { label: string; hint?: string; isCode?: boolean }) => (
	<label className="grid gap-1.5 text-sm font-semibold">
		{label}
		<input required {...rest} className={`h-[42px] w-full rounded border border-edge bg-button px-3.5 font-normal ${isCode ? 'font-mono text-lg tracking-[4px]' : 'text-[15px]'}`} />
		{hint && <small className="text-sm font-normal text-quiet">{hint}</small>}
	</label>
);

export const Problem = ({ error }: { error: Error | null }) => error && <p role="alert" className="text-warning">{error.message}</p>;

export const Note = ({ children }: { children: ReactNode }) =>
	<div role="alert" className="mb-4 rounded-md border border-[#5c4a35] bg-[#1b1711] px-4 py-3 text-warning">{children}</div>;

/** A question that has to be answered first. Escape means no. */
export function Ask({ title, children, yes, onYes, onClose }: { title: string; children: ReactNode; yes: ReactNode; onYes: () => void; onClose: () => void }) {
	const dialog = useRef<HTMLDialogElement>(null);
	useEffect(() => {
		const element = dialog.current;
		element?.showModal();
		return () => element?.close();
	}, []);
	return (
		<dialog ref={dialog} onCancel={onClose} aria-labelledby="question" className="m-auto max-w-[440px] rounded-md border border-edge bg-side p-6 text-ink backdrop:bg-[#04080ccc]">
			<h2 id="question" className="mb-2.5 font-title text-lg">{title}</h2>
			<p className="mb-5 text-quiet">{children}</p>
			<form className="flex justify-end gap-3" onSubmit={event => { event.preventDefault(); onYes(); onClose(); }}>
				<Button onClick={onClose}>Leave it on</Button>
				{yes}
			</form>
		</dialog>
	);
}
