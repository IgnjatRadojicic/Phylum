export interface PhoneSecretDto {
	secret: string;
	/** The same as a QR code, for the app to look at. */
	picture: string;
	/** The secret, sealed by the panel. It has to come back with the first code. */
	packed: string;
}
