export default function FormError({ error }: { error: Error | null }) {
	return error && <p role="alert" className="text-warning">{error.message}</p>;
}
