# The page of the panel

React, Tailwind CSS and TanStack Query. The C# side is `../Phylum.Panel`: it decides who may do what, and gives the data under `/api`.

| Folder in `src` | What is in it |
|---|---|
| `pages` | One file for each address. Puts components together, and has no logic of its own |
| `components` | What is seen, by area. `ui` knows nothing of servers or accounts and can be used anywhere |
| `hooks` | What a component needs to know or do, by area. Only they talk to the services |
| `api_services` | Which address gives what. An interface and its implementation for each area |
| `models`, `types` | The shapes of the data: `models` are what the C# side sends and gets |
| `contexts` | How far somebody has come with signing in, for all components |
| `helpers`, `utils` | `helpers` talk to the panel, `utils` only work something out |
| `constants` | Addresses, times and limits |

- What comes from the panel is never copied into state: TanStack Query has it, and all who need it share it.
- State is for what only this page knows, such as the chosen tab, and lies as far down as it can.
- An effect is only for things outside React, such as the size of an element. `npm run lint` checks that.

`npm ci && npm run dev` shows each change at once, with the data of a panel on this computer. `npm run lint && npm run build` before a commit.
