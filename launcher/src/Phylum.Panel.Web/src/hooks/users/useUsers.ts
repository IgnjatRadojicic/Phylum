import { useQuery } from '@tanstack/react-query';
import { UsersAPIService } from '../../api_services/users/UsersAPIService';
import { QUERY_KEYS } from '../../constants/queryKeys';

export const useUsers = () => useQuery({ queryKey: QUERY_KEYS.USERS, queryFn: ({ signal }) => UsersAPIService.getUsers(signal) });
