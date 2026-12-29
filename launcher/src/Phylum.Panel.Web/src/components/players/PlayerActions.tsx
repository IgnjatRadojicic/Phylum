import { useState } from 'react';
import { useAuth } from '../../hooks/auth/useAuth';
import { usePlayerCommand } from '../../hooks/players/usePlayerCommand';
import type { PlayerDto } from '../../models/players/PlayersDto';
import Button from '../ui/Button';
import Panel from '../ui/Panel';
import BanForm from './BanForm';
import KickForm from './KickForm';
import MuteForm from './MuteForm';

interface PlayerActionsProps {
	player: PlayerDto;
	isWhitelist: boolean;
}

/** All that can be done about one player. The comma behind the name shows the server where it ends: names can have numbers in them. */
export default function PlayerActions({ player, isWhitelist }: PlayerActionsProps) {
	const { name } = player;
	const { isAdmin } = useAuth();
	const { mutate, data, error, isPending } = usePlayerCommand();
	const [open, setOpen] = useState<'kick' | 'mute' | 'ban' | null>(null);

	function run(command: string) {
		setOpen(null);
		mutate(command);
	}

	const opener = (form: 'kick' | 'mute' | 'ban', label: string) => <Button aria-expanded={open === form} disabled={isPending} onClick={() => setOpen(open === form ? null : form)}>{label}</Button>;
	return (
		<Panel className="mb-6 grid gap-4 p-4">
			<div className="flex flex-wrap gap-3">
				{player.fleet !== null && opener('kick', 'Kick')}
				{player.mutedUntil ? <Button disabled={isPending} onClick={() => run(`unmute ${name}`)}>Let them write again</Button> : opener('mute', 'Mute')}
				{!player.isBanned && opener('ban', 'Ban')}
				{(player.isBanned || player.awayUntil) && <Button disabled={isPending} onClick={() => run(`unban ${name}`)}>{player.isBanned ? 'Lift the ban' : 'Let them come back now'}</Button>}
				{isWhitelist && (isAdmin || !player.isAllowed) && <Button disabled={isPending} onClick={() => run(`${player.isAllowed ? 'remove' : 'allow'} ${name}`)}>{player.isAllowed ? 'Take off the whitelist' : 'Put on the whitelist'}</Button>}
				<Button disabled={isPending} onClick={() => run(`newcode ${name}`)}>New recovery code</Button>
			</div>
			{open === 'kick' && <KickForm onKick={(minutes, reason) => run(`kick ${name}, ${minutes} ${reason}`)} isReasonNeeded={!isAdmin} isPending={isPending} />}
			{open === 'mute' && <MuteForm onMute={(minutes, reason) => run(`mute ${name}, ${minutes} ${reason}`)} isPending={isPending} />}
			{open === 'ban' && <BanForm onBan={(length, reason) => run(`ban ${name}, ${length} ${reason}`)} canBanForEver={isAdmin} isReasonNeeded={!isAdmin} isPending={isPending} />}
			{(error ?? data) && <p role="status" className={error ? 'text-warning' : 'text-quiet'}>{error?.message ?? data?.answer}</p>}
		</Panel>
	);
}
