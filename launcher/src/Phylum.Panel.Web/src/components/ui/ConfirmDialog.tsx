import type { ReactNode } from 'react';
import Button from './Button';
import Dialog from './Dialog';

interface ConfirmDialogProps {
	title: string;
	children: ReactNode;
	confirmLabel: string;
	confirmVariant: 'primary' | 'danger';
	cancelLabel: string;
	onConfirm: () => void;
	onCancel: () => void;
}

export default function ConfirmDialog({ title, children, confirmLabel, confirmVariant, cancelLabel, onConfirm, onCancel }: ConfirmDialogProps) {
	return (
		<Dialog title={title} onClose={onCancel}>
			<p className="mb-5 text-quiet">{children}</p>
			<div className="flex justify-end gap-3">
				<Button onClick={onCancel}>{cancelLabel}</Button>
				<Button variant={confirmVariant} onClick={onConfirm}>{confirmLabel}</Button>
			</div>
		</Dialog>
	);
}
