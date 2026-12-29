interface GamePictureProps {
	/** Undefined: this server has none of it. */
	src: string | undefined;
	size: number;
	isFaded?: boolean;
	/** For items: some are as dark as the page. */
	hasGround?: boolean;
}

/** A hero or an item. What it is stands beside it in words, so it has none of its own. */
export default function GamePicture({ src, size, isFaded = false, hasGround = false }: GamePictureProps) {
	return src
		? <img src={src} alt="" width={size} height={size} loading="lazy" className={`shrink-0 rounded ${isFaded ? 'opacity-50 grayscale' : ''} ${hasGround ? 'bg-raised' : ''}`} />
		: <span aria-hidden className="shrink-0 rounded bg-deep" style={{ width: size, height: size }} />;
}
