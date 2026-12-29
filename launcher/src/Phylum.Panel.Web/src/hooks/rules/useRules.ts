import { useQuery } from '@tanstack/react-query';
import { SettingsAPIService } from '../../api_services/settings/SettingsAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';

/** What can be changed, and within which limits. It is the same as long as the panel runs. */
export const useRules = () => useQuery({ queryKey: QUERY_KEYS.RULES, queryFn: ({ signal }) => SettingsAPIService.getRules(signal), staleTime: Infinity });
