import { RULE_PRESETS } from '../../constants/rules';
import type { RuleValues } from '../../models/rules/RuleDto';
import Button from '../ui/Button';

/** Fills all fields at once. Nothing counts before it is saved. */
export default function RulePresets({ onChoose }: { onChoose: (values: RuleValues) => void }) {
	return (
		<div className="flex flex-wrap items-center gap-3">
			<span className="text-quiet">Fill in how levels play:</span>
			{RULE_PRESETS.map(({ name, values }) => <Button key={name} onClick={() => onChoose(values)}>{name}</Button>)}
		</div>
	);
}
