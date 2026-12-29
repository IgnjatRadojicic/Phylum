import { useState } from 'react';
import { HISTORY_LABELS, NOTE_IS_KEPT } from '../../constants/players';
import { usePlayerCommand } from '../../hooks/players/usePlayerCommand';
import type { HistoryDto } from '../../models/players/PlayersDto';
import { formatDateTime } from '../../utils/format';
import Button from '../ui/Button';
import DataTable, { type Column } from '../ui/DataTable';
import Form from '../ui/Form';
import FormError from '../ui/FormError';
import TextField from '../ui/TextField';

interface PlayerHistoryProps {
	name: string;
	history: HistoryDto[];
}

const COLUMNS: Column<HistoryDto>[] = [
	{ header: 'When', render: one => <span className="whitespace-nowrap">{formatDateTime(one.at)}</span> },
	{ header: 'What', render: one => <b className="font-semibold whitespace-nowrap">{HISTORY_LABELS[one.kind]}</b> },
	{ header: 'Until', render: one => <span className="whitespace-nowrap">{one.until ? formatDateTime(one.until) : one.kind === 'Banned' ? 'For ever' : ''}</span> },
	{ header: 'Reason or note', render: one => <span className="[overflow-wrap:anywhere]">{one.text}</span> },
	{ header: 'By', render: one => one.by },
];

export default function PlayerHistory({ name, history }: PlayerHistoryProps) {
	const { mutate, data, error, isPending } = usePlayerCommand();
	const [notes, setNotes] = useState(0);  // A new form is an empty one
	return (
		<div className="grid gap-4">
			<Form<{ text: string }> key={notes} onSubmit={({ text }) => mutate(`note ${name}, ${text}`, { onSuccess: ({ answer }) => { if (answer.startsWith(NOTE_IS_KEPT)) setNotes(notes + 1); } })} className="flex flex-wrap items-end gap-3">
				<div className="min-w-52 flex-1"><TextField label="Write something down" hint="Only admins and moderators can read it. It cannot be deleted." name="text" maxLength={200} autoComplete="off" /></div>
				<div className="self-start pt-[27px]"><Button type="submit" disabled={isPending}>Add note</Button></div>
			</Form>
			<FormError error={error} />
			{data && !data.answer.startsWith(NOTE_IS_KEPT) && <p role="alert" className="text-warning">{data.answer}</p>}
			<DataTable columns={COLUMNS} rows={history} rowKey={one => `${one.at} ${one.kind} ${one.text}`} empty="Nothing was done about them yet." />
		</div>
	);
}
