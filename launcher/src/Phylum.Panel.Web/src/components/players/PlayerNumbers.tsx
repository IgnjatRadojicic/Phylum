import type { PlayerPageDto } from '../../models/players/PlayersDto';
import { formatDateTime, formatHours, formatNumber } from '../../utils/format';
import Panel from '../ui/Panel';
import PanelTitle from '../ui/PanelTitle';

interface PlayerNumbersProps {
	page: PlayerPageDto;
}

/** Out of the player's save, as the game server counts them. */
export default function PlayerNumbers({ page: { player, createdAt, numbers } }: PlayerNumbersProps) {
	const groups: { title: string; rows: [string, string][] }[] = [
		{ title: 'Here', rows: [['First here', formatDateTime(createdAt)], ['Last here', player.fleet === null ? formatDateTime(player.lastSeenAt) : 'Now'], ['Online in all', formatHours(player.onlineSeconds)]] },
		...numbers ? [
			{ title: 'Progress', rows: [['Level', formatNumber(numbers.level)], ['Experience', formatNumber(numbers.experience)], ['DNA', formatNumber(numbers.dna)], ['Heroes', formatNumber(numbers.heroes)], ['Levels finished', formatNumber(numbers.levelsFinished)]] },
			{
				title: 'Co-op', rows: [
					['Time in levels', formatHours(numbers.seconds)], ['Deaths', formatNumber(numbers.deaths)], ['Minions defeated', formatNumber(numbers.minions)], ['Lieutenants defeated', formatNumber(numbers.lieutenants)],
					['Bosses defeated', formatNumber(numbers.bosses)], ['Damage dealt', formatNumber(numbers.damageDealt)], ['Damage taken', formatNumber(numbers.damageTaken)], ['Healing', formatNumber(numbers.healing)],
				],
			},
			{ title: 'PvP', rows: [['Time in matches', formatHours(numbers.pvpSeconds)], ['Won', formatNumber(numbers.wins)], ['Lost', formatNumber(numbers.losses)], ['Players defeated', formatNumber(numbers.playerKills)], ['Deaths', formatNumber(numbers.pvpDeaths)]] },
		] satisfies { title: string; rows: [string, string][] }[] : [],
	];
	return (
		<>
			<div className="grid items-start gap-4 min-[760px]:grid-cols-2">
				{groups.map(({ title, rows }) => (
					<Panel key={title}>
						<PanelTitle>{title}</PanelTitle>
						<dl className="grid gap-2 px-4 py-3">
							{rows.map(([label, value]) => <div key={label} className="flex justify-between gap-4"><dt className="text-quiet">{label}</dt><dd className="font-semibold tabular-nums">{value}</dd></div>)}
						</dl>
					</Panel>
				))}
			</div>
			{!numbers && <p className="mt-4 text-quiet">There is no progress of theirs yet.</p>}
		</>
	);
}
