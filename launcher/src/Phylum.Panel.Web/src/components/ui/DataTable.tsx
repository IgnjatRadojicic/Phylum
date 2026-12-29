import type { ReactNode } from 'react';
import Panel from './Panel';

export interface Column<TRow> {
	header: string;
	render: (row: TRow) => ReactNode;
}

interface DataTableProps<TRow> {
	columns: Column<TRow>[];
	rows: TRow[];
	rowKey: (row: TRow) => string | number;
}

export default function DataTable<TRow>({ columns, rows, rowKey }: DataTableProps<TRow>) {
	return (
		<Panel className="overflow-x-auto">
			<table className="w-full text-left">
				<thead className="text-[13px] text-quiet">
					<tr>{columns.map(({ header }) => <th key={header} className="border-b border-line px-4 py-2.5 font-semibold">{header}</th>)}</tr>
				</thead>
				<tbody className="divide-y divide-line">
					{rows.map(row => (
						<tr key={rowKey(row)} className="hover:bg-button">{columns.map(({ header, render }) => <td key={header} className="px-4 py-2.5">{render(row)}</td>)}</tr>
					))}
				</tbody>
			</table>
		</Panel>
	);
}
