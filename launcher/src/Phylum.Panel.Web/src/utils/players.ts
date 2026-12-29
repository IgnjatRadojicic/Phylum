import type { PlayerDto } from '../models/players/PlayersDto';
import { formatDateTime } from './format';

/** What a host should know about somebody, in one line. */
export function describePlayer(player: PlayerDto, isWhitelist: boolean) {
	const notes = [
		player.isBanned && `Banned ${player.bannedUntil ? `until ${formatDateTime(player.bannedUntil)}` : 'for ever'}${player.banReason ? `: ${player.banReason}` : ''}`,
		player.mutedUntil && `Muted until ${formatDateTime(player.mutedUntil)}`,
		isWhitelist && !player.isAllowed && !player.isBanned && 'Not on the whitelist',
	];
	return notes.filter(Boolean).join('. ');
}
