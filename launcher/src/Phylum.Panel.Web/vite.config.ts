import tailwindcss from '@tailwindcss/vite';
import react from '@vitejs/plugin-react';
import { defineConfig } from 'vite';

const panel = 'http://localhost:42280';

export default defineConfig({
	plugins: [react(), tailwindcss()],
	build: {
		outDir: '../Phylum.Panel/wwwroot',
		emptyOutDir: true,
		assetsInlineLimit: 0,  // The panel allows no fonts or scripts that are written into the page
	},
	// "npm run dev" shows changes at once, with the data of a panel that runs on this computer
	server: {
		fs: { allow: ['..'] },  // The launcher's fonts and logo
		proxy: { '/api': { target: panel, changeOrigin: true, headers: { origin: panel } } },
	},
});
