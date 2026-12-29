import { useQuery } from '@tanstack/react-query';
import { DiaryAPIService } from '../../api_services/diary/DiaryAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';

export const useDiary = () => useQuery({ queryKey: QUERY_KEYS.DIARY, queryFn: ({ signal }) => DiaryAPIService.getEntries(signal) });
