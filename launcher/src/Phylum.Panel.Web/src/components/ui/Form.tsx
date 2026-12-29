import type { ReactNode, SubmitEvent } from 'react';

interface FormProps<TForm> {
	/** Gets what was typed in, by the names of the fields. */
	onSubmit: (form: TForm) => void;
	children: ReactNode;
	className?: string;
}

/** The browser keeps what is typed until it is sent. Nothing else needs it before, so it is no state, and no password lies in one. */
export default function Form<TForm extends Partial<Record<keyof TForm, string>>>({ onSubmit, children, className }: FormProps<TForm>) {
	function handleSubmit(event: SubmitEvent<HTMLFormElement>) {
		event.preventDefault();
		onSubmit(Object.fromEntries(new FormData(event.currentTarget)) as TForm);
	}
	return <form onSubmit={handleSubmit} className={className}>{children}</form>;
}
