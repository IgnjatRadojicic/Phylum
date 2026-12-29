interface AnswerProps {
	/** What the server said to the last command. */
	answer: string | undefined;
	error: Error | null;
}

export default function Answer({ answer, error }: AnswerProps) {
	return error ?? answer ? <p role="status" className={error ? 'text-warning' : 'text-quiet'}>{error?.message ?? answer}</p> : null;
}
