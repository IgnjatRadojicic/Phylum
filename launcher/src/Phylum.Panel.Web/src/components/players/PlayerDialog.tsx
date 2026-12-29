import type { PlayerDto } from '../../models/players/PlayersDto';
import { usePlayerCommand } from '../../hooks/players/usePlayerCommand';
import { describePlayer } from '../../utils/players';
import Button from '../ui/Button';
import Dialog from '../ui/Dialog';
import BanForm from './BanForm';
import EarlierSaves from './EarlierSaves';
import MuteForm from './MuteForm';

interface PlayerDialogProps {
	player: PlayerDto;
	isWhitelist: boolean;
	onClose: () => void;
}

/** All that can be done about one player. The comma behind the name shows the server where it ends: names can have numbers in them. */
export default function PlayerDialog({ player, isWhitelist, onClose }: PlayerDialogProps) {
	const { name } = player;
	const { mutate: run, data, error, isPending } = usePlayerCommand();
	return (
		<Dialog title={name} onClose={onClose} isWide>
			<div className="grid gap-5">
				<p className="text-quiet">{player.fleet === null ? 'Not here right now.' : `Plays${player.fleet && ` in ${player.fleet}`} right now.`} {describePlayer(player, isWhitelist)}</p>
				<div className="flex flex-wrap gap-3">
					{isWhitelist && !player.isAllowed && <Button disabled={isPending} onClick={() => run(`allow ${name}`)}>Put on the whitelist</Button>}
					{(isWhitelist ? player.isAllowed : player.fleet !== null) && <Button disabled={isPending} onClick={() => run(`remove ${name}`)}>{isWhitelist ? 'Take off the whitelist' : 'Send home'}</Button>}
					{player.isBanned && <Button disabled={isPending} onClick={() => run(`unban ${name}`)}>Lift the ban</Button>}
					{player.mutedUntil && <Button disabled={isPending} onClick={() => run(`unmute ${name}`)}>Let them write again</Button>}
					<Button disabled={isPending} onClick={() => run(`newcode ${name}`)}>New recovery code</Button>
				</div>
				{!player.isBanned && <BanForm onBan={(length, reason) => run(`ban ${name}, ${length} ${reason}`)} isPending={isPending} />}
				{!player.mutedUntil && <MuteForm onMute={minutes => run(`mute ${name}, ${minutes}`)} isPending={isPending} />}
				<EarlierSaves name={name} onRestore={number => run(`restore ${name}, ${number}`)} isPending={isPending} />
				{(error ?? data) && <p role="status" className={error ? 'text-warning' : 'whitespace-pre-wrap'}>{error?.message ?? data?.answer}</p>}
				<div className="flex justify-end"><Button onClick={onClose}>Close</Button></div>
			</div>
		</Dialog>
	);
}
