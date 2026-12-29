import js from '@eslint/js';
import reactHooks from 'eslint-plugin-react-hooks';
import { defineConfig } from 'eslint/config';
import tseslint from 'typescript-eslint';

// The rules for hooks are the ones that matter here: effects that name all they depend on, no state set where it could be worked out
export default defineConfig([
	{ files: ['src/**/*.{ts,tsx}'], extends: [js.configs.recommended, tseslint.configs.strict, reactHooks.configs.flat['recommended-latest']] },
]);
