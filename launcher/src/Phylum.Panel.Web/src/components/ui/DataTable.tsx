import type { ReactNode } from 'react';
import Panel from './Panel';

export interface Column<TRow, TSort extends string = never> {
	header: string;
	render: (row: TRow) => ReactNode;
	/** With it, a click on the header sorts by this column. */
	sortKey?: TSort;
}

interface DataTableProps<TRow, TSort extends string> {
	columns: Column<TRow, TSort>[];
	rows: TRow[];
	rowKey: (row: TRow) => string | number;
	sort?: { by: TSort; isDescending: boolean; onChange: (by: TSort) => void };
	/** What to say if there is nothing. */
	empty?: string;
}

export default function DataTable<TRow, TSort extends string = never>({ columns, rows, rowKey, sort, empty }: DataTableProps<TRow, TSort>) {
	return (
		<Panel className="overflow-x-auto">
			<table className="w-full text-left">
				<thead className="text-[13px] text-quiet">
					<tr>
						{columns.map(({ header, sortKey }) => {
							const isSorted = sortKey !== undefined && sort?.by === sortKey;
							return (
								<th key={header} aria-sort={isSorted ? sort.isDescending ? 'descending' : 'ascending' : undefined} className="border-b border-line px-4 py-2.5 font-semibold whitespace-nowrap">
									{sort && sortKey ? <button type="button" onClick={() => sort.onChange(sortKey)} className={`font-semibold hover:text-ink ${isSorted ? 'text-ink' : ''}`}>{header}{isSorted && (sort.isDescending ? ' ↓' : ' ↑')}</button> : header}
								</th>
							);
						})}
					</tr>
				</thead>
				<tbody className="divide-y divide-line">
					{rows.map(row => (
						<tr key={rowKey(row)} className="hover:bg-button">{columns.map(({ header, render }) => <td key={header} className="px-4 py-2.5">{render(row)}</td>)}</tr>
					))}
				</tbody>
			</table>
			{rows.length === 0 && empty && <p className="px-4 py-6 text-center text-quiet">{empty}</p>}
		</Panel>
	);
}
