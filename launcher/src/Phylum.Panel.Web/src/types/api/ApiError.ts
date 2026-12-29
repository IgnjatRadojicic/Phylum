/** Something the panel refused or could not do. Its message is meant for the host. */
export class ApiError extends Error {
	readonly status: number;

	/** The secret for the phone is worth nothing any more. */
	readonly isTooOld: boolean;

	constructor(message: string, status: number, isTooOld = false) {
		super(message);
		this.status = status;
		this.isTooOld = isTooOld;
	}
}
