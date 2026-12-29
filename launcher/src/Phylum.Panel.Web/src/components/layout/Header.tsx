import type { ReactNode } from 'react';
import logo from '../../../../Phylum.Launcher.Desktop/Assets/phylum-logo.png';

export default function Header({ children }: { children?: ReactNode }) {
	return (
		<header className="border-b border-line bg-side">
			<div className="mx-auto flex h-16 max-w-[1280px] items-center gap-3.5 px-6">
				<img src={logo} alt="" className="h-[46px]" />
				<span className="font-title text-[19px] tracking-[2px]">PHYLUM</span>
				{children}
			</div>
		</header>
	);
}
