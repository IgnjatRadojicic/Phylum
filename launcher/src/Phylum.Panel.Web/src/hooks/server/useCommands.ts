import { useMutation } from '@tanstack/react-query';
import { useState } from 'react';
import { ServerAPIService } from '../../api_services/server/ServerAPIService';

export interface CommandRecord {
	id: number;
	command: string;
	answer: string;
	isError: boolean;
}

/** Gives commands to the server, and keeps what it answered as long as the page is open. */
export function useCommands() {
	const [records, setRecords] = useState<CommandRecord[]>([]);
	const add = (command: string, answer: string, isError: boolean) => setRecords(all => [...all, { id: all.length, command, answer, isError }]);
	const { mutate: runCommand, isPending } = useMutation({
		mutationFn: ServerAPIService.command,
		onSuccess: ({ answer }, command) => add(command, answer, false),
		onError: (error, command) => add(command, error.message, true),
	});
	return { records, runCommand, isPending };
}
