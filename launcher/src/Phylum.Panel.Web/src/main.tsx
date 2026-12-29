import { MutationCache, QueryCache, QueryClient, QueryClientProvider } from '@tanstack/react-query';
import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import { meQuery, Trouble } from './api';
import { App } from './App';
import './style.css';

// Whatever is refused because nobody is signed in any more leads back to the way in
const onError = (error: Error) => { if (error instanceof Trouble && error.status === 401) client.invalidateQueries(meQuery); };

const client: QueryClient = new QueryClient({
	queryCache: new QueryCache({ onError }),
	mutationCache: new MutationCache({ onError }),
	defaultOptions: { queries: { retry: false } },  // Most ask again in a few seconds anyway
});

createRoot(document.getElementById('root')!).render(<StrictMode><QueryClientProvider client={client}><App /></QueryClientProvider></StrictMode>);
