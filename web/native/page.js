// native.html: convert .nam and .wav files in the browser, and list, load, play and remove them on the pedal.
import { MidiPedal, PedalFiles } from '../pedal.js?v=1.18.19';
import { KINDS, NAME, NativePedal, cleanName } from './files.js?v=1.18.19';

const $ = id => document.getElementById(id);
const WORDS = { nam: { one: 'capture', built: 'Built-in capture' }, cab: { one: 'cabinet', built: 'Built-in cabinet' } };
const MOST_BYTES = 20e6;
let midi = null, pedal = null, names = { nam: new Map(), cab: new Map() }, values = [0, 0, 0, 0], busy = '', queue = [], nextId = 0;

function el(tag, props = {}, ...children) {
  const node = Object.assign(document.createElement(tag), props);
  node.append(...children);
  return node;
}
function problem(text = '') { $('problem').textContent = text; $('problem').hidden = !text; }
function status() {
  const kind = busy ? 'busy' : pedal ? 'ok' : 'off';
  if ($('status').dataset.kind !== kind) $('status').dataset.kind = kind;
  const text = busy || (pedal ? 'Connected' : 'Not connected');
  if ($('status-text').textContent !== text) $('status-text').textContent = text;
  $('connect').textContent = pedal ? 'Read the pedal again' : 'Connect by USB';
  $('connect').classList.toggle('primary', !pedal);
  $('connect').disabled = !!busy;
}

/** One pedal operation at a time. `task` throws to report a problem, here or through `failed`. */
async function run(text, task, failed = problem) {
  if (busy) return;
  busy = text; problem(); render();
  try { await task(); } catch (error) { failed(error.message || String(error)); }
  busy = ''; render();
}
async function readPedal() {
  values = await pedal.values();
  for (const kind of ['nam', 'cab']) names[kind] = await pedal.list(kind);
}
function lost() {
  for (const item of queue) item.chosen = false;         // another pedal may hold other files
  midi?.close(); midi = pedal = null; names = { nam: new Map(), cab: new Map() };
  problem('The pedal was disconnected. Check its USB cable and connect again.'); render();
}
$('connect').onclick = () => run(pedal ? 'Reading the pedal…' : 'Connecting…', async () => {
  if (!pedal) {
    const link = await MidiPedal.connect(), found = new NativePedal(new PedalFiles(p => link.ask(p, p[1] === 0x07 ? 10000 : 1500)));
    try { await found.check(); } catch (error) { link.close(); throw error; }
    midi = link; pedal = found; midi.onlost = lost;
    for (const item of queue) item.chosen = false;       // chosen before this pedal's files were known
  }
  await readPedal();
});

// The pedal's own controls change the choice too.
setInterval(async () => {
  if (!pedal || busy || document.visibilityState !== 'visible') return;
  const asked = pedal;
  try {
    const now = await asked.values();
    if (pedal === asked && !busy && now.some((v, i) => v !== values[i])) { values = now; renderSlots(); }
  } catch { /* the next action reports a pedal that is gone */ }
}, 1500);

// ---- files to load ----
function convert(item, bytes) {
  const worker = new Worker(new URL('./worker.js?v=1.18.19', import.meta.url), { type: 'module' });
  const done = result => {
    worker.terminate();
    if (!queue.includes(item)) return;
    if (result.error) { item.state = 'failed'; item.note = result.error; } else {
      item.state = 'ready'; item.data = result.file;
      if (result.kept !== undefined) {
        const percent = Math.floor(result.kept * 100);
        item.warn = percent < 90;
        item.note = `Keeps ${percent}% of the cabinet's energy in the 10.7 ms the pedal plays.` + (item.warn ? ' It can sound different from the full file.' : '');
      } else item.note = 'Converted. Its level is matched to the other captures.';
    }
    render();
  };
  worker.onmessage = e => done(e.data);
  worker.onerror = () => done({ error: 'The converter could not start. Reload the page and try again.' });
  worker.postMessage({ kind: item.kind, name: item.name, bytes }, [bytes.buffer]);
}
async function take(files) {
  for (const file of files) {
    const kind = /\.nam$/i.test(file.name) ? 'nam' : /\.wav$/i.test(file.name) ? 'cab' : '';
    const item = { id: nextId++, kind, file: file.name, name: cleanName(file.name.replace(/\.[^.]+$/, '')), slot: 0, state: 'converting', note: 'Converting…' };
    queue.push(item);
    if (!kind) Object.assign(item, { state: 'failed', note: 'Only .nam captures and .wav cabinets can be loaded.' });
    else if (file.size > MOST_BYTES) Object.assign(item, { state: 'failed', note: 'This file is too large for a capture or a cabinet.' });
    else try { convert(item, new Uint8Array(await file.arrayBuffer())); } catch { Object.assign(item, { state: 'failed', note: 'This file could not be read.' }); }
  }
  render();
}
$('pick').onchange = e => { const files = [...e.target.files]; e.target.value = ''; take(files); };
for (const type of ['dragenter', 'dragover']) $('drop').addEventListener(type, e => { e.preventDefault(); $('drop').classList.add('over'); });
for (const type of ['dragleave', 'drop']) $('drop').addEventListener(type, e => { e.preventDefault(); $('drop').classList.remove('over'); });
$('drop').addEventListener('drop', e => take([...e.dataTransfer.files]));

/** Gives each file without a chosen slot the first empty one, so only a choice made here replaces a file on the pedal. */
function assignSlots() {
  const taken = { nam: new Set(), cab: new Set() };
  for (const item of queue) if (item.chosen) taken[item.kind].add(item.slot);
  for (const item of queue) {
    if (item.chosen || item.state === 'failed' || item.state === 'loading') continue;
    item.slot = 0;
    for (let slot = 1; slot <= KINDS[item.kind].slots && !item.slot; slot++)
      if (!names[item.kind].has(slot) && !taken[item.kind].has(slot)) { item.slot = slot; taken[item.kind].add(slot); }
  }
}
function load(item) {
  const slot = item.slot, name = cleanName(item.name);
  if (!slot) { item.state = 'ready'; item.bad = true; item.note = 'Choose a slot first.'; return render(); }
  run(`Loading ${name || item.file}…`, async () => {
    item.state = 'loading'; item.bad = item.warn = false; item.note = 'Loading. Keep the pedal connected; the sound may drop out.'; renderQueue();
    await pedal.add(item.kind, slot, item.data, name, p => { const bar = $(`bar-${item.id}`); if (bar) { bar.firstChild.style.width = `${Math.round(100 * p)}%`; bar.setAttribute('aria-valuenow', Math.round(100 * p)); } });
    queue = queue.filter(other => other !== item);
    await readPedal();
  }, text => { item.state = 'ready'; item.bad = true; item.note = text; });
}
function queueRow(item) {
  const row = el('li', {}, el('span', { className: 'filename', textContent: item.file }));
  const drop = el('button', { className: 'btn ghost', type: 'button', textContent: 'Discard', disabled: item.state === 'loading', onclick: () => { queue = queue.filter(other => other !== item); render(); $('pick').focus(); } });
  drop.setAttribute('aria-label', `Discard ${item.file}`);
  if (item.state === 'ready' || item.state === 'loading') {
    const input = el('input', { id: `name-${item.id}`, value: item.name, maxLength: NAME, disabled: item.state === 'loading', autocomplete: 'off', oninput: e => { item.name = e.target.value; } });
    const select = el('select', { disabled: item.state === 'loading', onchange: e => { item.slot = +e.target.value; item.chosen = item.slot > 0; render(); }, id: `slot-${item.id}` });
    if (!item.slot) select.append(el('option', { value: 0, textContent: 'All slots are in use: choose one to replace' }));
    for (let slot = 1; slot <= KINDS[item.kind].slots; slot++) {
      const held = names[item.kind].get(slot);
      select.append(el('option', { value: slot, textContent: held ? `${slot}: replace ${held}` : `${slot}: empty` }));
    }
    select.value = item.slot;
    const replaces = names[item.kind].has(item.slot);
    const go = el('button', { className: 'btn primary', type: 'button', textContent: replaces ? `Replace slot ${item.slot}` : 'Load to pedal', disabled: !pedal || !!busy, onclick: () => load(item) });
    row.append(el('label', {}, 'Name on the pedal', input), el('label', {}, item.kind === 'nam' ? 'Capture slot' : 'Cabinet slot', select), go, drop);
  } else row.append(drop);
  row.append(el('p', { className: `note${item.state === 'failed' || item.bad ? ' bad' : item.warn ? ' warn' : ''}`, textContent: item.state === 'ready' && !pedal ? `${item.note} Connect the pedal to load it.` : item.note }));
  if (item.state === 'failed' || item.bad) row.lastChild.setAttribute('role', 'alert');
  if (item.state === 'loading') {
    const bar = el('div', { className: 'meter', id: `bar-${item.id}`, role: 'progressbar' }, el('i'));
    for (const [k, v] of [['aria-label', `Loading ${item.file}`], ['aria-valuemin', 0], ['aria-valuemax', 100], ['aria-valuenow', 0]]) bar.setAttribute(k, v);
    row.append(bar);
  }
  return row;
}
function renderQueue() {
  assignSlots();
  const at = document.activeElement, id = $('queue').contains(at) ? at.id : '', from = at?.selectionStart, to = at?.selectionEnd;
  $('queue').replaceChildren(...queue.map(queueRow));
  const again = id && $(id);                             // another file finishing must not interrupt typing a name
  if (again && again !== document.activeElement) { again.focus(); if (from != null) again.setSelectionRange(from, to); }
}

// ---- files on the pedal ----
function play(kind, slot, name) { run(`Switching to ${name}…`, async () => { try { await pedal.select(kind, slot); } finally { values = await pedal.values(); } }); }
function remove(kind, slot, name) {
  $('confirm-title').textContent = `Remove ${name}?`;
  $('confirm-text').textContent = `This deletes the ${WORDS[kind].one} in slot ${slot} from the pedal. Keep the original file if you want to load it again.` +
    (values[KINDS[kind].value] === slot ? ` The pedal is using it now and will change to the ${WORDS[kind].built.toLowerCase()}.` : '');
  $('confirm').returnValue = '';
  $('confirm').onclose = () => { if ($('confirm').returnValue === 'ok') run(`Removing ${name}…`, async () => { await pedal.remove(kind, slot); await readPedal(); }); };
  $('confirm').showModal();
}
function slotRow(kind, slot, name) {
  const { value } = KINDS[kind], used = values[value] === slot, on = values[2] >> value & 1;
  const row = el('li', {}, el('span', { className: 'number', textContent: slot || '' }), el('span', { className: 'name', textContent: name }));
  if (used) row.append(el('span', { className: `pill ${on ? 'ok' : 'warn'}`, textContent: on ? 'IN USE' : 'SELECTED, OFF' }));
  else {
    const use = el('button', { className: 'btn small', type: 'button', textContent: 'Use', disabled: !!busy, onclick: () => play(kind, slot, name) });
    use.setAttribute('aria-label', `Use ${name}`); row.append(use);
  }
  if (slot) {
    const gone = el('button', { className: 'btn small danger', type: 'button', textContent: 'Remove', disabled: !!busy, onclick: () => remove(kind, slot, name) });
    gone.setAttribute('aria-label', `Remove ${name}`); row.append(gone);
  }
  return row;
}
function renderSlots() {
  for (const kind of ['nam', 'cab']) {
    const rows = pedal ? [slotRow(kind, 0, WORDS[kind].built), ...[...names[kind]].map(([slot, name]) => slotRow(kind, slot, name))]
      : [el('li', { className: 'empty', textContent: `Connect the pedal to see its ${WORDS[kind].one}s.` })];
    const list = $(`${kind}-list`), focused = list.contains(document.activeElement);
    list.replaceChildren(...rows);
    if (focused) list.focus();                           // the button may be gone: keep the keyboard's place
    $(`${kind}-used`).textContent = pedal ? `${names[kind].size} of ${KINDS[kind].slots} slots used` : '';
  }
}
function render() { status(); renderQueue(); renderSlots(); }

addEventListener('beforeunload', e => { if (busy.startsWith('Loading') || busy.startsWith('Removing')) e.preventDefault(); });
if (!navigator.requestMIDIAccess) problem('This browser has no Web MIDI. Use Chrome, Edge or Opera on a computer.');
render();
