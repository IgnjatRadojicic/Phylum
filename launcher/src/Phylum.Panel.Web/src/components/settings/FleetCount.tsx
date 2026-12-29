import { useFleets } from '../../hooks/fleets/useFleets';
import { formatSize } from '../../utils/format';
import Button from '../ui/Button';
import Form from '../ui/Form';
import FormError from '../ui/FormError';
import SelectField from '../ui/SelectField';
import RestartNotice from './RestartNotice';
import SettingsSection from './SettingsSection';

export default function FleetCount() {
	const { fleets, save, isSaving, error } = useFleets();
	if (!fleets) return <FormError error={error} />;
	const { prepared, running, wanted, memoryEach } = fleets;
	const options = Array.from({ length: prepared }, (_, i) => ({ value: String(i + 1), label: `${i + 1} of ${prepared}` }));
	return (
		<>
			{running > 0 && running !== wanted && <RestartNotice />}
			<Form<{ count: string }> onSubmit={({ count }) => save(Number(count))} className="mb-4">
				<SettingsSection title="Fleets">
					<SelectField label="How many run" name="count" defaultValue={String(wanted)} options={options}
						hint={`${memoryEach ? `Each takes up to ${formatSize(memoryEach)} of memory. ` : ''}For more than ${prepared}, change COMPOSE_PROFILES in the file .env beside compose.yaml`} />
					<div className="self-center"><Button type="submit" disabled={isSaving}>Save the number</Button></div>
					<FormError error={error} />
				</SettingsSection>
			</Form>
		</>
	);
}
