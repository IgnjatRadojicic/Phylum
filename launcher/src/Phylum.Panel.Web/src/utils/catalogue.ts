import { API } from '../constants/api';

export const heroPicture = (noun: number) => `${API.BASE_URL}/catalogue/heroes/${noun}`;

export const itemPicture = (picture: number) => `${API.BASE_URL}/catalogue/items/${picture}`;

/** Every word has to be in it somewhere, in any order. */
export function fitsSearch(text: string, search: string) {
	const all = text.toLowerCase();
	return search.toLowerCase().split(/\s+/).every(word => all.includes(word));
}

/** For a list to choose from, with "all" in front. */
export const withAll = (label: string, all: readonly string[], labels: Record<string, string> = {}) =>
	[{ value: '', label }, ...all.map(value => ({ value, label: labels[value] ?? value }))];
