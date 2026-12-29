import type { ReactNode, SubmitEvent } from 'react';
import Panel from './Panel';

interface FormProps<TForm> {
	/** Gets what was typed in, by the names of the fields. */
	onSubmit: (form: TForm) => void;
	children: ReactNode;
}

/** The browser keeps what is typed until it is sent. Nothing else needs it before, so it is no state, and no password lies in one. */
export default function Form<TForm extends Record<keyof TForm, string>>({ onSubmit, children }: FormProps<TForm>) {
	function handleSubmit(event: SubmitEvent<HTMLFormElement>) {
		event.preventDefault();
		onSubmit(Object.fromEntries(new FormData(event.currentTarget)) as TForm);
	}
	return <Panel><form onSubmit={handleSubmit} className="grid gap-4 px-6 py-[22px]">{children}</form></Panel>;
}
