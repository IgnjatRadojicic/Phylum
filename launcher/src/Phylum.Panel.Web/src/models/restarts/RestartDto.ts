export interface RestartPlanDto {
	isOn: boolean;
	/** Such as "04:30". */
	time: string;
	/** Such as "Europe/Belgrade". */
	zone: string;
	warns: boolean;
}

export interface RestartDto {
	plan: RestartPlanDto;
	nextAt: string | null;
}
