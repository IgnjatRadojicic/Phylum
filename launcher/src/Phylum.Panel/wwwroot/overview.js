'use strict';
// Asks again and again how the server is, and shows it. All text is put in as text, never as HTML: a log can have anything in it.
const byId = id => document.getElementById(id);
const make = (tag, text, name) => Object.assign(document.createElement(tag), { textContent: text ?? '', className: name ?? '' });
const nameOf = service => service === 'door' ? 'Door' : 'Fleet ' + service.slice(6);
const megabytes = bytes => Math.round(bytes / 1048576);
const stateWords = { start: 'Starting', stop: 'Stopping. Everybody gets their progress first', restart: 'Restarting. Everybody gets their progress first' };
let chosen = 'door', next = '', shown = '', asking = 0;

async function ask(place) {
	const answer = await fetch(place, { headers: { Accept: 'application/json' }, redirect: 'manual' });
	if (answer.type === 'opaqueredirect') location.reload();  // Signed out meanwhile
	return answer.ok ? answer.json() : null;
}

function since(time) {
	const minutes = Math.max(0, Math.floor((Date.now() - new Date(time)) / 60000));
	if (minutes < 60) return `${minutes} min`;
	return minutes < 2880 ? `${Math.floor(minutes / 60)} h ${minutes % 60} min` : `${Math.floor(minutes / 1440)} days`;
}

async function look() {
	const status = await ask('/live/status').catch(() => null);
	const services = status?.services ?? [], door = services.find(one => one.name === 'door');
	const doing = status?.doing?.toLowerCase(), running = services.filter(one => one.isRunning);
	byId('state').textContent = !status ? 'The switch does not answer' : doing ? stateWords[doing] : door?.isRunning ? `On for ${since(door.since)}` : 'Off';
	byId('start').disabled = !status || !!doing || running.length === services.length;
	byId('restart').disabled = byId('stop').disabled = !status || !!doing || running.length === 0;
	byId('problem').hidden = !status?.problem;
	byId('problem').firstElementChild.textContent = status?.problem ?? '';
	byId('values').replaceChildren(...services.map(one => {
		const value = make('div', '', 'value' + (one.isRunning ? ' on' : ''));
		const number = make('b', one.isRunning ? `${megabytes(one.memory)} MB ` : 'Off');
		if (one.isRunning) number.append(make('span', `of ${megabytes(one.memoryLimit)}, processor ${one.processor.toFixed(0)} %`));
		value.append(make('small', nameOf(one.name)), number);
		return value;
	}));
	const names = services.map(one => one.name).join();
	if (names !== shown) {
		shown = names;
		byId('tabs').replaceChildren(...services.map(one => {
			const tab = make('button', nameOf(one.name));
			tab.type = 'button';
			tab.setAttribute('role', 'tab');
			tab.setAttribute('aria-selected', one.name === chosen);
			tab.onclick = () => {
				chosen = one.name;
				next = '';
				byId('log').replaceChildren();
				[...byId('tabs').children].forEach(other => other.setAttribute('aria-selected', other === tab));
				read();
			};
			return tab;
		}));
	}
}

async function read() {
	const mine = ++asking, part = await ask(`/live/log/${chosen}?after=${encodeURIComponent(next)}`).catch(() => null);
	if (!part || mine !== asking) return;  // Another tab was chosen meanwhile
	const log = byId('log'), isAtEnd = log.scrollHeight - log.scrollTop - log.clientHeight < 40;
	next = part.next;
	for (const line of part.lines) {
		const [, level, text] = /^(?:\d\d:\d\d:\d\d )?(?:(info|warn|fail|crit): [\w.]+\[\d+\] ?)?(.*)$/.exec(line.text);
		log.append(make('i', new Date(line.at).toLocaleTimeString([], { hour12: false }) + ' '), make('span', text + '\n', level && level !== 'info' ? 'warn' : ''));
	}
	while (log.childNodes.length > 4000) log.firstChild.remove();
	if (isAtEnd && part.lines.length) log.scrollTop = log.scrollHeight;
}

const drawing = 'http://www.w3.org/2000/svg';
function draw(name, parts, text) {
	const element = document.createElementNS(drawing, name);
	for (const [key, value] of Object.entries(parts)) element.setAttribute(key, value);
	if (text !== undefined) element.textContent = text;
	return element;
}

// One line, one hour. The scale ends at a round number above the highest value
function chart(box, moments, pick) {
	const unit = box.dataset.unit, width = Math.max(300, box.clientWidth), height = 150, left = 48, right = width - 14, top = 14, bottom = 122;
	const values = moments.map(pick), highest = Math.max(1, ...values), step = 10 ** Math.floor(Math.log10(highest));
	const most = [1, 2, 4, 6, 8, 10].map(n => n * step).find(n => n >= highest);
	const end = Date.now(), start = end - 3600000;
	const x = moment => left + (right - left) * Math.max(0, (new Date(moment.at) - start) / 3600000), y = value => bottom - (bottom - top) * value / most;
	const picture = draw('svg', { viewBox: `0 0 ${width} ${height}`, role: 'img', 'aria-label': `The last hour, now ${values.at(-1) ?? 0}${unit}` });
	for (const value of [0, most / 2, most]) {
		picture.append(draw('line', { class: 'grid', x1: left, x2: right, y1: y(value), y2: y(value) }), draw('text', { x: left - 8, y: y(value) + 4, 'text-anchor': 'end' }, value));
	}
	picture.append(draw('text', { x: left, y: bottom + 18 }, '1 h ago'), draw('text', { x: right, y: bottom + 18, 'text-anchor': 'end' }, 'now'));
	if (moments.length > 1) {
		const line = moments.map((moment, i) => `${i ? 'L' : 'M'}${x(moment).toFixed(1)} ${y(values[i]).toFixed(1)}`).join(' ');
		picture.append(draw('path', { class: 'area', d: `${line} L${x(moments.at(-1))} ${bottom} L${x(moments[0])} ${bottom}Z` }), draw('path', { class: 'curve', d: line }));
	}
	const cross = draw('line', { class: 'cross', y1: top, y2: bottom, visibility: 'hidden' }), spot = draw('circle', { class: 'spot', r: 5, visibility: 'hidden' });
	picture.append(cross, spot);
	const tip = make('div', '', 'tip');
	tip.hidden = true;
	const holder = make('div', '', 'chart');
	holder.append(picture, tip);
	holder.onpointermove = event => {
		if (!moments.length) return;
		const at = event.clientX - picture.getBoundingClientRect().left;
		const near = moments.reduce((best, moment, i) => Math.abs(x(moment) - at) < Math.abs(x(moments[best]) - at) ? i : best, 0), place = x(moments[near]);
		for (const [key, value] of [['x1', place], ['x2', place], ['visibility', 'visible']]) cross.setAttribute(key, value);
		for (const [key, value] of [['cx', place], ['cy', y(values[near])], ['visibility', 'visible']]) spot.setAttribute(key, value);
		tip.textContent = `${new Date(moments[near].at).toLocaleTimeString([], { hour12: false })}  ${values[near]}${unit}`;
		tip.style.left = `${Math.min(right - 60, Math.max(left + 60, place))}px`;
		tip.hidden = false;
	};
	holder.onpointerleave = () => {
		tip.hidden = true;
		cross.setAttribute('visibility', 'hidden');
		spot.setAttribute('visibility', 'hidden');
	};
	box.querySelector('.now').textContent = values.length ? values.at(-1) + unit : '';
	box.replaceChildren(box.firstElementChild, holder);
}

async function hour() {
	const moments = await ask('/live/hour').catch(() => null);
	if (!moments || document.querySelector('.chart .tip:not([hidden])')) return;  // Not under somebody's pointer
	chart(byId('processor'), moments, moment => moment.processor);
	chart(byId('memory'), moments, moment => moment.memory);
}

for (const button of document.querySelectorAll('[data-ask]')) button.onclick = () => byId(button.dataset.ask).showModal();
for (const button of document.querySelectorAll('[data-close]')) button.onclick = () => button.closest('dialog').close();
look().then(read);
hour();
setInterval(look, 3000);
setInterval(read, 2000);
setInterval(hour, 15000);
