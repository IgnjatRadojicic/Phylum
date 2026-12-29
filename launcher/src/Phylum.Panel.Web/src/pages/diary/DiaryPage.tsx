import DiaryTable from '../../components/diary/DiaryTable';
import PageTitle from '../../components/layout/PageTitle';
import Notice from '../../components/ui/Notice';
import { useDiary } from '../../hooks/diary/useDiary';

export default function DiaryPage() {
	const { data: entries = [], error } = useDiary();
	return (
		<>
			<PageTitle title="Diary" subtitle="Who did what here. Nobody can delete from it." />
			<Notice message={error?.message} />
			<DiaryTable entries={entries} />
		</>
	);
}
