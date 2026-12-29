import type { ComponentProps } from 'react';
import Form from '../ui/Form';
import Panel from '../ui/Panel';

export default function AuthForm<TForm extends Partial<Record<keyof TForm, string>>>(props: Omit<ComponentProps<typeof Form<TForm>>, 'className'>) {
	return <Panel><Form {...props} className="grid gap-4 px-6 py-[22px]" /></Panel>;
}
