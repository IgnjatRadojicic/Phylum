import { useEffect, useRef, useState } from 'react';

/** How wide an element is now. Give it the ref. */
export function useElementWidth<T extends HTMLElement>(initial: number) {
	const ref = useRef<T>(null);
	const [width, setWidth] = useState(initial);
	useEffect(() => {
		if (!ref.current) return;
		const observer = new ResizeObserver(([entry]) => {
			if (entry) setWidth(entry.contentRect.width);
		});
		observer.observe(ref.current);
		return () => observer.disconnect();
	}, []);
	return { ref, width };
}
