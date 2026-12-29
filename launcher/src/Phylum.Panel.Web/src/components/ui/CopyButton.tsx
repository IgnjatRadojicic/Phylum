import { useState } from 'react';
import Button from './Button';

export default function CopyButton({ text }: { text: string }) {
	const [isCopied, setIsCopied] = useState(false);
	async function copy() {
		await navigator.clipboard.writeText(text);
		setIsCopied(true);
	}
	return <Button onClick={() => void copy()}>{isCopied ? 'Copied' : 'Copy'}</Button>;
}
