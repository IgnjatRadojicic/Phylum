import { useEffect, useId, useRef, type ReactNode } from 'react';
import Button from './Button';

interface ConfirmDialogProps {
	title: string;
	children: ReactNode;
	confirmLabel: string;
	confirmVariant: 'primary' | 'danger';
	cancelLabel: string;
	onConfirm: () => void;
	/** Escape means no as well. */
	onCancel: () => void;
}

/** It is open as long as it is on the page. */
export default function ConfirmDialog({ title, children, confirmLabel, confirmVariant, cancelLabel, onConfirm, onCancel }: ConfirmDialogProps) {
	const ref = useRef<HTMLDialogElement>(null);
	const titleId = useId();
	useEffect(() => {
		const dialog = ref.current;
		dialog?.showModal();  // Only the browser's own order puts it above everything and keeps the keyboard inside
		return () => dialog?.close();
	}, []);
	return (
		<dialog ref={ref} onCancel={onCancel} aria-labelledby={titleId} className="m-auto max-w-[440px] rounded-md border border-edge bg-side p-6 text-ink backdrop:bg-[#04080ccc]">
			<h2 id={titleId} className="mb-2.5 font-title text-lg">{title}</h2>
			<p className="mb-5 text-quiet">{children}</p>
			<div className="flex justify-end gap-3">
				<Button onClick={onCancel}>{cancelLabel}</Button>
				<Button variant={confirmVariant} onClick={onConfirm}>{confirmLabel}</Button>
			</div>
		</dialog>
	);
}
