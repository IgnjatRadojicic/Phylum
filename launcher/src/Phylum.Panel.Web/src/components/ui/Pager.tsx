import Button from './Button';

interface PagerProps {
	/** Beginning with 0. */
	page: number;
	pageSize: number;
	total: number;
	onChange: (page: number) => void;
}

/** Only there if there is more than one page. */
export default function Pager({ page, pageSize, total, onChange }: PagerProps) {
	const pages = Math.ceil(total / pageSize);
	if (pages <= 1) return null;
	return (
		<nav aria-label="Pages" className="mt-4 flex items-center justify-end gap-4">
			<Button disabled={page === 0} onClick={() => onChange(page - 1)}>Previous</Button>
			<span className="text-quiet">Page {page + 1} of {pages}</span>
			<Button disabled={page >= pages - 1} onClick={() => onChange(page + 1)}>Next</Button>
		</nav>
	);
}
