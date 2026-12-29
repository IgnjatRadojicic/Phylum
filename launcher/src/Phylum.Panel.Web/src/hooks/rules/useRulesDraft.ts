import { useState } from 'react';
import type { RuleValues } from '../../models/rules/RuleDto';
import type { SettingsDto } from '../../models/settings/SettingsDto';

/** The number of a fleet, or "all". */
export type RuleScope = string;

export const ALL_FLEETS: RuleScope = 'all';

/** What is typed in for the server and for each fleet, until it is saved. An empty field means "as usual", and for a fleet "as on the server". */
export function useRulesDraft({ rules, fleetRules }: Pick<SettingsDto, 'rules' | 'fleetRules'>) {
	const [draft, setDraft] = useState<Record<RuleScope, RuleValues>>({ ...fleetRules, [ALL_FLEETS]: rules });

	const setAll = (scope: RuleScope, values: RuleValues) => setDraft(before => ({ ...before, [scope]: values }));

	function setValue(scope: RuleScope, name: string, value: string) {
		setDraft(before => {
			const others = Object.fromEntries(Object.entries(before[scope] ?? {}).filter(([other]) => other !== name));
			return { ...before, [scope]: value === '' ? others : { ...others, [name]: value } };
		});
	}

	function toSettings(): Pick<SettingsDto, 'rules' | 'fleetRules'> {
		const { [ALL_FLEETS]: all = {}, ...fleets } = draft;
		return { rules: all, fleetRules: Object.fromEntries(Object.entries(fleets).filter(([, values]) => Object.keys(values).length > 0)) };
	}

	return { valuesOf: (scope: RuleScope) => draft[scope] ?? {}, setValue, setAll, toSettings };
}
