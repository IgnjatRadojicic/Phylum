import { useCallback, useLayoutEffect, useRef, type UIEvent } from 'react';

const TOLERANCE = 40;

/** Keeps the end of a box in view when its content changes, unless somebody has scrolled up to read. */
export function useStickToBottom<T extends HTMLElement>(content: unknown) {
	const ref = useRef<T>(null);
	const isAtBottom = useRef(true);  // Not state: nothing on the page looks different because of it
	useLayoutEffect(() => {
		if (ref.current && isAtBottom.current) ref.current.scrollTop = ref.current.scrollHeight;
	}, [content]);
	const onScroll = useCallback(({ currentTarget: box }: UIEvent<T>) => {
		isAtBottom.current = box.scrollHeight - box.scrollTop - box.clientHeight < TOLERANCE;
	}, []);
	return { ref, onScroll };
}
