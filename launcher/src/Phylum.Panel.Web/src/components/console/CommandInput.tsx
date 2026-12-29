import { useState, type KeyboardEvent, type RefObject, type SubmitEvent } from 'react';
import Button from '../ui/Button';

interface CommandInputProps {
	inputRef: RefObject<HTMLInputElement | null>;
	value: string;
	onChange: (value: string) => void;
	onRun: (command: string) => void;
	isPending: boolean;
	/** What was typed before, for the arrow keys. */
	earlier: string[];
}

export default function CommandInput({ inputRef, value, onChange, onRun, isPending, earlier }: CommandInputProps) {
	const [stepsBack, setStepsBack] = useState(0);

	function handleSubmit(event: SubmitEvent<HTMLFormElement>) {
		event.preventDefault();
		if (!value.trim()) return;
		setStepsBack(0);
		onRun(value.trim());
	}

	function handleKeyDown(event: KeyboardEvent<HTMLInputElement>) {
		const step = { ArrowUp: 1, ArrowDown: -1 }[event.key];
		if (!step) return;
		event.preventDefault();
		const next = Math.min(earlier.length, Math.max(0, stepsBack + step));
		setStepsBack(next);
		onChange(next ? earlier[earlier.length - next] ?? '' : '');
	}

	return (
		<form onSubmit={handleSubmit} className="flex items-center gap-2 border-t border-line p-2">
			<input ref={inputRef} value={value} onChange={event => onChange(event.target.value)} onKeyDown={handleKeyDown} aria-label="Command" placeholder="who" maxLength={280} autoComplete="off" spellCheck={false} autoFocus
				className="h-[42px] min-w-0 flex-1 rounded border border-edge bg-button px-3.5 font-mono text-sm placeholder:text-faint" />
			<Button type="submit" variant="primary" disabled={isPending || !value.trim()}>Run</Button>
		</form>
	);
}
