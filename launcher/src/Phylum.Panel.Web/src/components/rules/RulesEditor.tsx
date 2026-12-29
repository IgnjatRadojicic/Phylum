import { useState } from 'react';
import { applyPreset, RULE_GROUPS } from '../../constants/rules';
import { ALL_FLEETS, useRulesDraft, type RuleScope } from '../../hooks/rules/useRulesDraft';
import type { RuleDto } from '../../models/rules/RuleDto';
import type { SettingsDto } from '../../models/settings/SettingsDto';
import SettingsSection from '../settings/SettingsSection';
import Button from '../ui/Button';
import Form from '../ui/Form';
import Panel from '../ui/Panel';
import Tabs from '../ui/Tabs';
import RuleField from './RuleField';
import RulePresets from './RulePresets';

interface RulesEditorProps {
	catalogue: RuleDto[];
	settings: SettingsDto;
	fleetCount: number;
	onSave: (settings: SettingsDto) => void;
	isSaving: boolean;
	isSaved: boolean;
}

export default function RulesEditor({ catalogue, settings, fleetCount, onSave, isSaving, isSaved }: RulesEditorProps) {
	const { valuesOf, setValue, setAll, toSettings } = useRulesDraft(settings);
	const [scope, setScope] = useState<RuleScope>(ALL_FLEETS);

	const isAll = scope === ALL_FLEETS;
	const tabs = [{ id: ALL_FLEETS, label: 'All fleets' }, ...Array.from({ length: fleetCount }, (_, i) => ({ id: String(i + 1), label: `Only ${settings.fleetNames[i] ?? `Fleet ${i + 1}`}` }))];
	const ruleOf = (name: string) => catalogue.find(rule => rule.name === name);
	const inheritedOf = (rule: RuleDto) => isAll ? rule.usual : valuesOf(ALL_FLEETS)[rule.name] ?? rule.usual;

	return (
		<Form onSubmit={() => onSave({ ...settings, ...toSettings() })} className="grid gap-4">
			<Panel>
				{fleetCount > 1 && <Tabs tabs={tabs} activeId={scope} onSelect={setScope} />}
				<div className="grid gap-3 p-4">
					<p className="text-quiet">{isAll ? 'An empty field is as in the original game, which is what stands there in grey.' : 'An empty field is as in all fleets, which is what stands there in grey.'} Heroes and their abilities stay as they are.</p>
					<RulePresets onChoose={preset => setAll(scope, applyPreset(valuesOf(scope), preset))} />
				</div>
			</Panel>
			{RULE_GROUPS.filter(group => isAll || !group.isForAllFleets).map(group => (
				<SettingsSection key={group.title} title={group.title}>
					{group.rules.map(({ name, label, hint }) => {
						const rule = ruleOf(name);
						return rule && <RuleField key={name} rule={rule} label={label} hint={hint} value={valuesOf(scope)[name] ?? ''} inherited={inheritedOf(rule)} onChange={value => setValue(scope, name, value)} />;
					})}
				</SettingsSection>
			))}
			<div className="flex items-center gap-4">
				<Button type="submit" variant="primary" disabled={isSaving}>Save</Button>
				{isSaved && !isSaving && <span role="status" className="text-quiet">Saved</span>}
			</div>
		</Form>
	);
}
