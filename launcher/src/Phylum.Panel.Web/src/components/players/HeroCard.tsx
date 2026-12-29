import type { CatalogueHeroDto } from '../../models/catalogue/CatalogueDto';
import { heroPicture } from '../../utils/catalogue';
import GamePicture from '../ui/GamePicture';
import TextButton from '../ui/TextButton';

interface HeroCardProps {
	hero: CatalogueHeroDto;
	isOwned: boolean;
	isInSquad: boolean;
	/** Null: only an admin can. */
	onChange: ((hero: CatalogueHeroDto) => void) | null;
	isPending: boolean;
}

export default function HeroCard({ hero, isOwned, isInSquad, onChange, isPending }: HeroCardProps) {
	return (
		<li className="grid justify-items-center gap-0.5 rounded-md border border-line bg-side px-3 pt-3 pb-3.5 text-center">
			<GamePicture src={heroPicture(hero.noun)} size={104} isFaded={!isOwned} />
			<b className={`font-semibold ${isOwned ? '' : 'text-quiet'}`}>{hero.name}</b>
			<span className="text-sm text-quiet">{hero.genesis} {hero.class}</span>
			<span className="text-sm text-quiet">{isInSquad ? 'In a squad' : isOwned ? 'Unlocked' : 'Locked'}</span>
			{onChange && <div className="mt-1.5"><TextButton disabled={isPending} onClick={() => onChange(hero)}>{isOwned ? 'Lock' : 'Unlock'}</TextButton></div>}
		</li>
	);
}
