import { useEffect, useId, useRef, type ReactNode } from 'react';

interface DialogProps {
	title: string;
	children: ReactNode;
	/** With Escape as well. */
	onClose: () => void;
	isWide?: boolean;
}

/** It is open as long as it is on the page. */
export default function Dialog({ title, children, onClose, isWide = false }: DialogProps) {
	const ref = useRef<HTMLDialogElement>(null);
	const titleId = useId();
	useEffect(() => {
		const dialog = ref.current;
		dialog?.showModal();  // Only the browser's own order puts it above everything and keeps the keyboard inside
		return () => dialog?.close();
	}, []);
	return (
		<dialog ref={ref} onCancel={onClose} aria-labelledby={titleId} className={`m-auto w-full rounded-md border border-edge bg-side p-6 text-ink backdrop:bg-[#04080ccc] ${isWide ? 'max-w-[680px]' : 'max-w-[440px]'}`}>
			<h2 id={titleId} className="mb-2.5 font-title text-lg">{title}</h2>
			{children}
		</dialog>
	);
}
