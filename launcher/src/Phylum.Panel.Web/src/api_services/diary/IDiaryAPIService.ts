import type { DiaryEntryDto } from '../../models/diary/DiaryEntryDto';

export interface IDiaryAPIService {
	getEntries(signal?: AbortSignal): Promise<DiaryEntryDto[]>;
}
