import { useAuth } from '../../hooks/auth/useAuth';
import { useCatalogue } from '../../hooks/catalogue/useCatalogue';
import { useBelongings } from '../../hooks/players/useBelongings';
import { usePlayerCommand } from '../../hooks/players/usePlayerCommand';
import Answer from '../ui/Answer';
import Notice from '../ui/Notice';
import PlayerHeroes from './PlayerHeroes';
import PlayerItems from './PlayerItems';
import WaitingChanges from './WaitingChanges';

interface PlayerBelongingsProps {
	name: string;
	kind: 'heroes' | 'items';
}

export default function PlayerBelongings({ name, kind }: PlayerBelongingsProps) {
	const { isAdmin } = useAuth();
	const { data: catalogue, error: noCatalogue } = useCatalogue();
	const { data: belongings, error } = useBelongings(name);
	const { mutate, data: answer, error: failed } = usePlayerCommand();
	return (
		<div className="grid gap-4">
			<Notice message={(error ?? noCatalogue)?.message} />
			{belongings && <WaitingChanges changes={belongings.changes} onWithdraw={isAdmin ? change => mutate(`withdraw ${name}, ${change.id}`) : null} />}
			<Answer answer={answer?.answer} error={failed} />
			{belongings?.heroes === null && <p className="text-quiet">There is no progress of theirs yet. What you unlock or grant arrives after their first visit.</p>}
			{belongings && catalogue && (kind === 'heroes' ? <PlayerHeroes name={name} belongings={belongings} catalogue={catalogue} /> : <PlayerItems name={name} belongings={belongings} catalogue={catalogue} />)}
		</div>
	);
}
