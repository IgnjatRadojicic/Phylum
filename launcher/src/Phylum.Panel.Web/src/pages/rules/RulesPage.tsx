import PageTitle from '../../components/layout/PageTitle';
import RulesEditor from '../../components/rules/RulesEditor';
import RestartNotice from '../../components/settings/RestartNotice';
import Notice from '../../components/ui/Notice';
import { DOOR } from '../../constants/server';
import { useRules } from '../../hooks/rules/useRules';
import { useServerStatus } from '../../hooks/server/useServerStatus';
import { useSettings } from '../../hooks/settings/useSettings';

export default function RulesPage() {
	const { data: catalogue } = useRules();
	const { data: status } = useServerStatus();
	const { answer, error, save, isSaving, isSaved } = useSettings();
	return (
		<>
			<PageTitle title="Game rules" subtitle="How the game plays on this server" />
			<Notice message={error?.message ?? answer?.problems.join(' ')} />
			{answer?.needsRestart && <RestartNotice />}
			{answer && catalogue && status && (
				<RulesEditor catalogue={catalogue} settings={answer.settings} fleetCount={status.services.filter(service => service.name !== DOOR).length} onSave={save} isSaving={isSaving} isSaved={isSaved} />
			)}
		</>
	);
}
