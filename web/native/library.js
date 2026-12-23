// The editor's library for the 48 kHz firmware with native NAM (app.js, NAMS & IRS): convert .nam files in the
// browser, and load, rename and remove the captures. It shows in place of the FCM models; cabinets are the IR files (app.js).
import { CAPTURES, NAME, cleanName } from './files.js?v=1.18.19';
import { convertFile } from './convert.js?v=1.18.19';

const pad2 = n => String(n).padStart(2, '0');
function el(tag, props = {}, ...children) {
  const node = Object.assign(document.createElement(tag), props);
  node.append(...children);
  return node;
}

/** Give every converted file without a chosen slot the first empty one: only the user's own choice replaces a file. */
export function assignSlots(queue, held) {
  const taken = new Set(queue.filter(item => item.chosen).map(item => item.slot));
  for (const item of queue) {
    if (item.chosen || !item.kind || item.state === 'failed') continue;
    item.slot = 0;
    for (let slot = 1; slot <= CAPTURES && !item.slot; slot++)
      if (!held[slot] && !taken.has(slot)) { item.slot = slot; taken.add(slot); }
  }
}

export class NativeLibrary {
  /** hooks: store() (store.js Store of a connected 48 kHz pedal, or null), busy(), exclusive(what, fn), ask, toast,
   *  list(ul, rows, empty) (app.js), target() and use(target, number) for "Use in this block". */
  constructor(root, hooks) {
    Object.assign(this, { root, hooks, queue: [], held: {}, target: null });
    this.pick = el('input', { type: 'file', accept: '.nam', multiple: true });
    this.pick.onchange = e => { const files = [...e.target.files]; e.target.value = ''; this.take(files); };
    const drop = el('label', { className: 'drop small' }, this.pick, el('b', { textContent: 'Choose files or drop them here' }), el('small', { textContent: 'NAM A2 captures (.nam) for the NAM block' }));
    this.items = el('ul', { className: 'library queue nativequeue' }); this.items.setAttribute('aria-label', 'Files to load');
    this.all = el('button', { className: 'btn primary small', type: 'button', textContent: 'Load all', onclick: () => this.loadAll() });
    this.notice = el('p', { className: 'banner', hidden: true }); this.notice.setAttribute('role', 'status');
    this.result = el('div', { className: 'banner upload-result', hidden: true }); this.result.setAttribute('role', 'status');
    this.used = el('div', { className: 'micro' }); this.ul = el('ul', { className: 'library' }); this.ul.setAttribute('aria-labelledby', 'native-nam-title');
    root.replaceChildren(this.notice, this.result,
      el('section', { className: 'panel pad' }, el('div', { className: 'panelhead flat' }, el('h2', { textContent: 'Add captures' }), this.all), drop, this.items),
      el('section', { className: 'panel pad nativelist' }, el('div', { className: 'panelhead flat' }, el('div', {}, el('h2', { id: 'native-nam-title', textContent: 'Captures' }), this.used)), this.ul));
  }

  /** Another pedal, or none: chosen slots and targets belonged to the one before. */
  reset() { this.target = null; this.result.hidden = true; this.held = {}; for (const item of this.queue) item.chosen = false; this.render(); }
  /** The captures on the pedal, { number: { label, crc } } (store.js amps). */
  show(held) { this.held = held; this.render(); }
  /** Files are being added for the block in `target` (its "Use in this block" follows). */
  open(target) { this.target = target; this.pick.focus(); }
  get waiting() { return this.queue.some(item => item.state !== 'failed'); }

  async take(files) {
    for (const file of files) { const item = await convertFile(file, () => this.render()); this.queue.push(item); this.render(); }
  }
  ready() { return this.queue.filter(item => item.state === 'ready'); }
  blocked() { const store = this.hooks.store(); return !store || store.fileAccess === false || this.hooks.busy(); }

  async load(items) {
    const store = this.hooks.store(); if (this.blocked()) return;
    assignSlots(this.queue, this.held);
    const without = items.find(item => !item.slot);
    if (without) { without.bad = true; without.note = 'Every slot is in use. Choose one to replace.'; this.render(); return; }
    const replaced = items.filter(item => this.held[item.slot]);
    if (replaced.length && !await this.hooks.ask(replaced.length === 1 ? `Replace "${this.held[replaced[0].slot].label}"?` : `Replace ${replaced.length} files?`,
      'The files in those slots are deleted from the pedal. Presets that use the slots will play the new ones.', 'Replace', { danger: true })) return;
    let last = null;
    const ok = await this.hooks.exclusive(items.length > 1 ? `Loading ${items.length} files` : `Loading ${cleanName(items[0].name) || items[0].file}`, async () => {
      for (const item of items) {
        item.state = 'loading'; item.bad = item.warn = false; item.note = 'Loading. Keep the pedal connected; the sound may drop out.'; this.render();
        try { await store.nativePut('nam', item.slot, item.name, item.data, part => this.progress(item, part)); }
        catch (e) { item.state = 'ready'; item.bad = true; item.note = e.message || 'The file could not be loaded.'; throw e; }
        this.queue = this.queue.filter(other => other !== item); last = item;
      }
    });
    if (last && ok) this.loaded(last, items.length); else this.render();
  }
  loadAll() { return this.load(this.ready()); }
  progress(item, part) { const bar = this.root.querySelector(`[data-bar="${item.id}"]`); if (bar) { bar.firstChild.style.width = `${Math.round(100 * part)}%`; bar.setAttribute('aria-valuenow', Math.round(100 * part)); } }
  loaded(item, count) {
    const { slot } = item, target = this.target || this.hooks.target(), name = cleanName(item.name) || item.file;
    const use = target && el('button', { className: 'btn primary small', type: 'button', textContent: 'Use in this block', onclick: () => this.hooks.use(target, slot) });
    this.result.replaceChildren(el('div', {}, el('strong', { textContent: count > 1 ? `${count} files are ready` : `${name} · capture ${pad2(slot)} is ready` }),
      el('span', { textContent: count > 1 ? 'Stored on the pedal. Choose them in the NAM block, then save your preset.' : 'Stored on the pedal. Choose it in the NAM block, then save your preset.' })), el('div', { className: 'actions' }, ...(use && count === 1 ? [use] : [])));
    this.result.hidden = false; this.target = null; this.render();
  }

  async rename(slot) {
    const store = this.hooks.store(), now = this.held[slot]; if (!now || this.blocked()) return;
    const name = await this.hooks.ask(`Rename capture ${pad2(slot)}`, 'Change the name stored on the pedal. The slot and the sound stay the same.', 'Save', {
      input: { label: `Name (up to ${NAME} characters)`, value: now.label, maxLength: NAME, validate: v => cleanName(v) ? '' : 'Enter a name.' } });
    if (name == null || cleanName(name) === now.label || store !== this.hooks.store()) return;
    if (await this.hooks.exclusive(`Renaming capture ${pad2(slot)}`, async () => {
      const file = await store.library.get('nam', slot); if (!file) throw new Error('That slot is empty now.');
      await store.nativePut('nam', slot, name, file.data);
    })) this.hooks.toast(`Renamed to "${cleanName(name)}".`, 'ok');
  }
  async remove(slot) {
    const store = this.hooks.store(), now = this.held[slot]; if (!now || this.blocked()) return;
    if (!await this.hooks.ask(`Remove "${now.label}"?`, `This deletes capture ${pad2(slot)} from the pedal. A NAM block set to it plays the guitar without an amp until the slot is filled again. Keep the original file if you want to load it again.`, 'Remove', { danger: true })) return;
    if (store !== this.hooks.store()) return;
    if (await this.hooks.exclusive(`Removing ${now.label}`, () => store.nativeRemove('nam', slot))) this.hooks.toast(`"${now.label}" removed.`, 'ok');
  }

  row(item) {
    const busy = this.hooks.busy(), info = el('div', { className: 'info' }), li = el('li', { className: item.state === 'failed' || item.bad ? 'q-failed' : item.state === 'ready' ? 'q-done' : '' },
      el('div', { className: 'libicon', textContent: item.kind ? 'NAM' : '–' }), info), buttons = el('div', { className: 'btns' });
    if (item.state === 'ready' || item.state === 'loading') {
      const off = item.state === 'loading';
      const name = el('input', { id: `native-name-${item.id}`, value: item.name, maxLength: NAME, disabled: off, autocomplete: 'off', oninput: e => { item.name = e.target.value; } });
      const slot = el('select', { id: `native-slot-${item.id}`, disabled: off, onchange: e => { item.slot = Number(e.target.value); item.chosen = item.slot > 0; this.render(); } });
      if (!item.slot) slot.append(el('option', { value: 0, textContent: 'Choose a slot to replace' }));
      for (let n = 1; n <= CAPTURES; n++) { const held = this.held[n]; slot.append(el('option', { value: n, textContent: `${pad2(n)} · ${held ? `replace ${held.label}` : 'empty'}` })); }
      slot.value = item.slot;
      info.append(el('div', { className: 'inputrow' }, el('label', {}, el('span', { className: 'inputlabel', textContent: 'Name' }), name),
        el('label', {}, el('span', { className: 'inputlabel', textContent: 'Capture slot' }), slot)));
      buttons.append(el('button', { className: 'btn primary small', type: 'button', textContent: this.held[item.slot] ? 'Replace' : 'Load to pedal', disabled: this.blocked(), onclick: () => this.load([item]) }));
    } else info.append(el('b', { textContent: item.file }));
    const note = el('small', { textContent: item.state === 'ready' && !this.hooks.store() ? `${item.note} Connect the pedal to load it.` : item.note });
    if (item.state === 'failed' || item.bad) note.setAttribute('role', 'alert');
    info.append(note);
    if (item.state === 'loading') {
      const bar = el('div', { className: 'meter' }, el('i')); bar.dataset.bar = item.id; bar.setAttribute('role', 'progressbar');
      for (const [k, v] of [['aria-label', `Loading ${item.file}`], ['aria-valuemin', 0], ['aria-valuemax', 100], ['aria-valuenow', 0]]) bar.setAttribute(k, v);
      info.append(bar);
    }
    const discard = el('button', { className: 'btn ghost small', type: 'button', textContent: 'Discard', disabled: busy, onclick: () => { this.queue = this.queue.filter(other => other !== item); this.render(); this.pick.focus(); } });
    discard.setAttribute('aria-label', `Discard ${item.file}`); buttons.append(discard); li.append(buttons);
    return li;
  }
  render() {
    const store = this.hooks.store(), unread = store?.fileAccess === false;
    this.notice.hidden = !unread;
    this.notice.textContent = unread ? 'This build of the 48 kHz firmware cannot list or load files over USB. Install a newer build, or manage the files on the pedal.' : '';
    assignSlots(this.queue, this.held);
    // another file finishing must not interrupt typing a name
    const at = document.activeElement, id = at && this.items.contains(at) ? at.id : '', from = at?.selectionStart, to = at?.selectionEnd;
    this.items.replaceChildren(...this.queue.map(item => this.row(item)));
    const again = id && document.getElementById(id);
    if (again) { again.focus(); if (from != null) again.setSelectionRange?.(from, to); }
    this.all.hidden = this.ready().length < 2; this.all.disabled = this.blocked();
    const slots = Object.keys(this.held).map(Number).sort((a, b) => a - b);
    this.used.textContent = !store ? 'Not connected' : unread ? 'Not readable with this firmware' : `${slots.length} of ${CAPTURES} used`;
    this.hooks.list(this.ul, slots.map(slot => ({ tag: pad2(slot), name: this.held[slot].label, own: true, sub: `capture ${pad2(slot)}`, buttons: [
      ['Rename', 'ghost', () => this.rename(slot), `Rename capture ${pad2(slot)}`], ['Remove', 'danger', () => this.remove(slot), `Remove capture ${pad2(slot)}`]] })),
    !store ? 'Connect the pedal to see its captures.' : unread ? '' : 'No captures yet. The NAM block plays the guitar without an amp.');
  }
}
