/** Something went wrong, for a whole page. */
export default function Notice({ message }: { message: string | null | undefined }) {
	return message ? <div role="alert" className="mb-4 rounded-md border border-[#5c4a35] bg-[#1b1711] px-4 py-3 text-warning">{message}</div> : null;
}
