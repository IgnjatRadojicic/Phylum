import PageTitle from '../../components/layout/PageTitle';
import PlayerTable from '../../components/players/PlayerTable';
import WaitingTable from '../../components/players/WaitingTable';
import Notice from '../../components/ui/Notice';
import Pager from '../../components/ui/Pager';
import Tabs from '../../components/ui/Tabs';
import TextField from '../../components/ui/TextField';
import { PLAYERS_ON_A_PAGE, PLAYERS_TABS } from '../../constants/players';
import { usePlayerCommand } from '../../hooks/players/usePlayerCommand';
import { usePlayers } from '../../hooks/players/usePlayers';
import { usePlayersQuestion } from '../../hooks/players/usePlayersQuestion';
import { countOf } from '../../utils/players';

export default function PlayersPage() {
	const { tab, question, showTab, searchFor, goToPage, sortBy } = usePlayersQuestion();
	const { data, error } = usePlayers(question);
	const allowing = usePlayerCommand();
	return (
		<>
			<PageTitle title="Players" subtitle={data && `${data.counts.here} here now, ${data.counts.all} have an account`} />
			<Notice message={(allowing.error ?? error)?.message} />
			<div className="mb-4"><Tabs tabs={PLAYERS_TABS.map(({ id, label }) => ({ id, label: data ? `${label} (${countOf(id, data.counts)})` : label }))} activeId={tab} onSelect={showTab} /></div>
			{allowing.data && <p role="status" className="mb-4 text-quiet">{allowing.data.answer}</p>}
			{data && tab === 'Waiting' && <WaitingTable waiting={data.waiting} onAllow={number => allowing.mutate(`allow @${number}`)} />}
			{data && tab !== 'Waiting' && (
				<>
					<div className="mb-4 max-w-sm"><TextField label="Search" type="search" required={false} value={question.search} onChange={event => searchFor(event.target.value)} /></div>
					<PlayerTable players={data.players} isWhitelist={data.isWhitelist} question={question} onSort={sortBy} />
					<Pager page={question.page} pageSize={PLAYERS_ON_A_PAGE} total={data.found} onChange={goToPage} />
				</>
			)}
		</>
	);
}
