import ConfirmDialog from '../ui/ConfirmDialog';

const QUESTIONS = {
	Stop: {
		title: 'Stop the server?',
		variant: 'danger',
		text: 'Everybody is sent home with their progress. That can take a minute. Nobody can join until you start it again, and after a restart of the computer it stays off as well.',
	},
	Restart: {
		title: 'Restart the server?',
		variant: 'primary',
		text: 'Everybody is sent home with their progress, and can join again a minute later.',
	},
} as const;

export type RiskyAction = keyof typeof QUESTIONS;

interface ServerActionDialogProps {
	action: RiskyAction;
	onConfirm: () => void;
	onCancel: () => void;
}

/** Asks before something that players notice. */
export default function ServerActionDialog({ action, onConfirm, onCancel }: ServerActionDialogProps) {
	const { title, variant, text } = QUESTIONS[action];
	return <ConfirmDialog title={title} confirmLabel={action} confirmVariant={variant} cancelLabel="Leave it on" onConfirm={onConfirm} onCancel={onCancel}>{text}</ConfirmDialog>;
}
