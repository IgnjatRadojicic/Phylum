import PageTitle from '../../components/layout/PageTitle';
import ChatSettings from '../../components/settings/ChatSettings';
import FleetCount from '../../components/settings/FleetCount';
import GeneralSettings from '../../components/settings/GeneralSettings';
import RestartNotice from '../../components/settings/RestartNotice';
import RestartPlan from '../../components/settings/RestartPlan';
import StorageSettings from '../../components/settings/StorageSettings';
import Button from '../../components/ui/Button';
import Form from '../../components/ui/Form';
import Notice from '../../components/ui/Notice';
import { useSettings } from '../../hooks/settings/useSettings';
import { toSettings, type SettingsForm } from '../../utils/settingsForm';

export default function SettingsPage() {
	const { answer, error, save, isSaving, isSaved } = useSettings();
	return (
		<>
			<PageTitle title="Settings" subtitle="How much memory the door and the fleets get is in the file .env beside compose.yaml." />
			<Notice message={error?.message ?? answer?.problems.join(' ')} />
			{answer?.needsRestart && <RestartNotice />}
			<FleetCount />
			<RestartPlan />
			{answer && (
				<Form<SettingsForm> onSubmit={form => save(toSettings(form, answer.settings))} className="grid gap-4">
					<GeneralSettings settings={answer.settings} />
					<ChatSettings chat={answer.settings.chat} />
					<StorageSettings settings={answer.settings} />
					<div className="flex items-center gap-4">
						<Button type="submit" variant="primary" disabled={isSaving}>Save</Button>
						{isSaved && !isSaving && <span role="status" className="text-quiet">Saved</span>}
					</div>
				</Form>
			)}
		</>
	);
}
