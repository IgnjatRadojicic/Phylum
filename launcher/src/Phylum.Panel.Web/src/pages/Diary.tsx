import { useQuery } from '@tanstack/react-query';
import { diaryQuery } from '../api';
import { Box, Note, Title } from '../ui';

const when = new Intl.DateTimeFormat('sv-SE', { dateStyle: 'short', timeStyle: 'medium' });  // 2026-12-29 14:05:09, in the host's own time

export function Diary() {
	const { data, error } = useQuery(diaryQuery);
	return (
		<>
			<div className="mb-[22px]"><Title about="Who did what here. Nobody can delete from it.">Diary</Title></div>
			{error && <Note>{error.message}</Note>}
			<Box>
				<table className="w-full text-left">
					<thead className="text-[13px] text-quiet"><tr>{['When', 'Who', 'What'].map(name => <th key={name} className="border-b border-line px-4 py-2.5 font-semibold">{name}</th>)}</tr></thead>
					<tbody className="divide-y divide-line">
						{data?.map(entry => (
							<tr key={entry.id} className="hover:bg-button">
								<td className="px-4 py-2.5">{when.format(new Date(entry.at))}</td>
								<td className="px-4 py-2.5 font-semibold">{entry.who}</td>
								<td className="px-4 py-2.5">{entry.what}</td>
							</tr>
						))}
					</tbody>
				</table>
			</Box>
		</>
	);
}
