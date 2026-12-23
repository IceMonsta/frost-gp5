// Frost web: connection, navigation, live editor, AMP models, cabinets, presets, firmware.
// Device protocols live in pedal.js / store.js / live.js / firmware.js; this file is the page glue.
import { MidiPedal, PedalFiles, checkRecord, recordLabel, crc32 } from './pedal.js?v=1.18.19';
import { BlePedal } from './ble.js?v=1.18.19';
import { Store, PRESETS, parsePresetFile, recordCrc, assetName } from './store.js?v=1.18.19';
import { convertIr, readWav, irWav } from './ir.js?v=1.18.19';
import { LiveView, loadCatalog, useCatalog, isNative, hasCab, formatValue } from './live.js?v=1.18.19';
import { chainColor } from './color.js?v=1.18.19';
import { niceName, gearKind } from './gear.js?v=1.18.19';
import { initFirmware, isBusy } from './firmware.js?v=1.18.19';
import { SetlistView } from './setlist_view.js?v=1.18.19';
import { SetlistStore } from './setlist.js?v=1.18.19';
import { simulatedPedal } from './sim.js?v=1.18.19';
import { DemoStore, readPresetRecord, buildPresetRecord } from './demo_store.js?v=1.18.19';
import { isOld, playedBlock, wholeCatalog } from './gain_filters.js?v=1.18.19';
import { storedValuesToHuman } from './stored_units.js?v=1.18.19';
import { NativeLibrary } from './native/library.js?v=1.18.19';
import { CAPTURES } from './native/files.js?v=1.18.19';
import { libraryRoute, fileKind, matchingSlots, useLibraryFile, suggestedSlot } from './model_library.js?v=1.18.19';
import { startI18n, keepName, translate } from './i18n.js?v=1.18.19';
import { startSkins } from './skin.js?v=1.18.19';
import { startPoster } from './poster.js?v=1.18.19';
import { ControllerView } from './controller_view.js?v=1.18.19';
import { LooperView } from './looper_view.js?v=1.18.19';
import { TunerPedal } from './tuner_view.js?v=1.18.19';
import { MetronomeView } from './metronome_view.js?v=1.18.19';
import { UsageView } from './usage_view.js?v=1.18.19';
import { LevelMeters } from './level_meter.js?v=1.18.19';
import { afterConnect as reportUsage } from './telemetry.js?v=1.18.19';
import { tempo, attachPedalTapSender } from './tempo.js?v=1.18.19';
import { detectFrost } from './onboarding.js?v=1.18.19';
import { startDiagnostics, openDiagnostic } from './diagnostic.js?v=1.18.19';
import { openBugReport } from './bug_report.js?v=1.18.19';
import { openInputPanel } from './input_panel.js?v=1.18.19';
import { firmwareVersion } from './telemetry.js?v=1.18.19';

export const VERSION = '1.18.19';
const $ = id => document.getElementById(id);
const pad2 = i => String(i).padStart(2, '0');
const state = {
  mode: 'off',        // off | connecting | frost | demo
  checking: false, detectedFrost: false,
  op: null,           // a running device operation ('firmware', 'Writing MODEL 03', ...): blocks conflicting ones
  pedal: null, files: null, store: null, models: {}, cabs: {}, presets: {},
  record: null, nam: null, worker: null, cab: null, dirty: false, train: null, bakeCab: null,
  compare: null,      // while comparing with the saved preset: { index, snap (the edited chain), hist (its undo history) }
};
// NAM captures waiting for, in or done with conversion, one at a time (see the conversion queue below).
// { file, name, nam, status: waiting | converting | done | written | failed, record, quality, model, saved, error }
const queue = [];
let queueRun = false;   // Start conversion was pressed: waiting captures convert one by one until none is left
function queueBusy() { return queue.some(q => q.status === 'converting'); }
$('version').textContent = VERSION;
startDiagnostics();
startI18n();
startSkins();
startPoster();

// ---------- feedback: status, toasts, banner, dialog ----------
function status(kind, text, ready = false) { const el = $('status'); el.dataset.kind = kind; el.toggleAttribute('data-ready', ready); $('status-text').textContent = text; }   // ready: a pedal with Frost is there, not connected yet
function showStatus() {
  studioDevice();
  dispatchEvent(new Event('frost:status'));   // pages that follow the connection (the Controller's light picker)
  if (state.mode === 'frost' && state.reconnecting) return status('busy', 'Bluetooth dropped · reconnecting…');
  if (state.op) return status('busy', state.op === 'firmware' ? 'Installing firmware…' : state.op + '…');
  if (state.mode === 'connecting') return status('busy', 'Connecting…');
  if (state.mode === 'frost') return status('ok', 'Connected · Frost');
  if (state.mode === 'demo') return status('demo', 'Demo · simulated pedal');
  if (state.detectedFrost) return status('ok', 'Frost detected · ready to connect', true);
  status($('status').dataset.kind === 'error' ? 'error' : 'off', $('status').dataset.kind === 'error' ? $('status-text').textContent : 'Not connected');
}
// Unsaved edits kept so they can be put back (see "unsaved edits" below); declared here because renderDirty reads them.
const DRAFT_KEY = 'frost-live-draft';
let draft = null, draftTimer = 0, offered = null;
function toast(text, kind = '') {
  const t = document.createElement('div'); t.className = 'toast ' + kind; t.textContent = text; t.setAttribute('role', kind === 'bad' ? 'alert' : 'status');
  $('toasts').appendChild(t); setTimeout(() => t.remove(), kind === 'bad' ? 7000 : 4200);
}
function notice(text, { firmware = false, title = 'Something went wrong' } = {}) {
  $('notice-text').textContent = text || ''; $('notice').hidden = !text;
  $('notice-title').textContent = title;
  $('notice').className = 'banner ' + (firmware ? 'warn' : 'bad');
  $('notice-firmware').hidden = !text || !firmware;
}
$('notice-close').onclick = () => notice('');
/** Promise<bool> (or the typed text when `input` is given, or the chosen numbers
 * when `selects` [{label, options: [[value, text]], value}] is given; null on cancel). */
function ask(title, text, ok = 'OK', { danger = false, input = null, selects = null } = {}) {
  const d = $('confirm');
  $('confirm-title').textContent = title; $('confirm-text').textContent = text;
  $('confirm-ok').textContent = ok; $('confirm-ok').className = 'btn ' + (danger ? 'danger' : 'primary');
  $('confirm-input-label').hidden = !input;
  $('confirm-input').setCustomValidity('');
  if (input) { $('confirm-input-name').textContent = input.label; $('confirm-input').value = input.value; $('confirm-input').maxLength = input.maxLength ?? 16; }
  const box = $('confirm-selects'); box.textContent = ''; box.hidden = !selects;
  const picks = (selects || []).map(s => {
    const label = document.createElement('label'), name = document.createElement('span'), sel = document.createElement('select');
    name.className = 'inputlabel'; name.textContent = s.label;
    for (const [v, t] of s.options) sel.add(new Option(t, v));
    sel.value = String(s.value); label.append(name, sel); box.append(label); return sel;
  });
  d.returnValue = '';
  // Resolved from the buttons themselves (the dialog's close event alone proved unreliable),
  // with Escape (cancel) and a close from elsewhere as fallbacks; settles exactly once.
  return new Promise(resolve => {
    let settled = false;
    const finish = yes => {
      if (settled) return;
      if (yes && input?.validate) {
        const error = input.validate($('confirm-input').value);
        $('confirm-input').setCustomValidity(error || '');
        if (error) { $('confirm-input').reportValidity(); return; }
      }
      settled = true;
      d.onclose = d.oncancel = $('confirm-ok').onclick = $('confirm-cancel').onclick = null;
      const value = input ? (yes ? $('confirm-input').value : null) : selects ? (yes ? picks.map(p => Number(p.value)) : null) : yes;
      if (d.open) d.close(yes ? 'ok' : 'cancel');
      resolve(value);
    };
    $('confirm-ok').onclick = e => { e.preventDefault(); finish(true); };
    $('confirm-cancel').onclick = e => { e.preventDefault(); finish(false); };
    d.oncancel = () => finish(false);
    $('confirm-input').onkeydown = e => { if (e.key === 'Enter') { e.preventDefault(); finish(true); } };   // Enter renames
    $('confirm-input').oninput = () => $('confirm-input').setCustomValidity('');
    d.onclose = () => finish(d.returnValue === 'ok');
    if (!d.open) d.showModal();
    (input ? $('confirm-input') : picks[0] || $('confirm-ok')).focus();
  });
}

// ---------- navigation ----------
const TITLES = { live: 'EDITOR', models: 'NAMS & IRS', presets: 'PRESETS', setlists: 'SETLISTS', controller: 'CONTROLLER', looper: 'LOOPER', metronome: 'DRUMS', firmware: 'FIRMWARE', about: 'ABOUT & CREDITS' };
let tunerPedal = null;   // the tuner pedal of the Editor's board (made below, before the board)
let libraryKind = 'amps';
const MODELS_HINT = $('models-hint').textContent, nativeStore = () => !!state.store?.native;
function show(view, focus = false) {
  const route = libraryRoute(view); view = route.view;
  if (!TITLES[view]) view = 'live';
  if (view !== 'live' && state.compare) {   // leaving the Editor: the page goes back to the edits
    if (state.op || isBusy()) {   // endCompare can't run now: stay on the Editor rather than leave the board inert on the saved version
      if (location.hash !== '#live') history.replaceState(null, '', '#live');
      toast(`Wait until ${state.op ? `"${state.op}"` : 'the running operation'} finishes, then leave the Editor: your edits are still being compared.`, 'bad');
      return;
    }
    endCompare(true);
  }
  if (route.kind) libraryKind = route.kind;
  if (view !== 'live') tunerPedal?.stop();   // the tuner listens only while the Editor is shown (the Looper keeps playing elsewhere)
  for (const s of document.querySelectorAll('.view')) s.hidden = s.id !== 'view-' + view;
  for (const a of document.querySelectorAll('[data-view]')) { const on = a.dataset.view === view; a.classList.toggle('active', on); if (on) a.setAttribute('aria-current', 'page'); else a.removeAttribute('aria-current'); }
  showLibrary();
  $('breadcrumb').textContent = 'STUDIO / ' + TITLES[view];
  if (focus) $('content').focus({ preventScroll: true });
}
/** The library's panes: Amp models and Cabinet IRs, on the 48 kHz firmware its NAM captures in place of the first. */
function showLibrary() {
  const native = nativeStore();
  for (const kind of ['amps', 'cabs']) {
    $('models-' + kind).hidden = libraryKind !== kind || (native && kind === 'amps');
    $('models-tab-' + kind).setAttribute('aria-pressed', libraryKind === kind);
  }
  $('view-models').classList.toggle('native', native);   // the Flat skins show both lists at once (color-poster.css)
  $('models-native').hidden = !native || libraryKind !== 'amps';
  $('models-tab-amps').textContent = native ? 'NAM captures' : 'Amp models';
  $('models-tab-amps').setAttribute('aria-controls', native ? 'models-native' : 'models-amps');
  $('models-hint').textContent = native ? 'Drop .nam captures and cabinet .wav files anywhere on this page to add them. They are converted in this browser and stay on your computer.' : MODELS_HINT;
}
const go = view => { if (location.hash !== '#' + view) location.hash = view; else show(view); };
addEventListener('hashchange', () => { show(location.hash.slice(1), true); scrollTo({ top: 0 }); });
show(location.hash.slice(1));

// ---------- connection ----------
tunerPedal = new TunerPedal({ toast: (text, kind) => toast(text, kind), changed: () => { paintTuner(); live.redraw(); } });
const paintTuner = () => $('tuner-toggle').setAttribute('aria-pressed', String(tunerPedal.shown));
$('tuner-toggle').onclick = () => tunerPedal.toggle();
paintTuner();
const live = new LiveView($('chain-strip'), $('inspector'), {
  tuner: tunerPedal,
  models: () => state.models,
  cabs: () => state.cabs,
  filesUnknown: () => state.store?.fileAccess === false,
  addFile: (kind, slot) => openImport(kind, slot),
  state: t => { $('live-state').textContent = t; },
  edited: () => { if (state.partial) clearPartial(); if (!state.dirty) { state.dirty = true; renderDirty(); } keepDraft(); },
  refused: (t, kind = 'bad') => toast(t, kind),
  limit: kind => limitPopup(kind),
  changed: () => { if (!state.op) refreshCurrent(); },   // the chain changed (maybe a preset switched on the pedal)
  confirm: (title, text) => ask(title, text, 'Remove', { danger: true }),
  lost: () => lost(),
  effects: () => { lib.seen = null; renderPresets(); },   // this pedal has the other GAIN and filters (gain_filters.js): show its presets with them
});
live.addEventListener('history', () => renderEditTools());
function renderDirty() {
  const p = $('edit-state'), shown = state.mode === 'frost' || state.mode === 'demo', cmp = !!state.compare;
  p.hidden = !shown || cmp;
  p.className = 'presetstate sr-only ' + (state.dirty ? 'dirty' : 'clean');
  p.textContent = state.dirty ? 'Unsaved changes' : 'No unsaved changes';
  $('compare-banner').hidden = !(shown && cmp);
  $('demo-badge').hidden = state.mode !== 'demo';
  $('preset-dirty').hidden = !(shown && state.dirty);
  const dot = $('live-dirty-dot'); if (dot) { dot.hidden = !shown || cmp; dot.classList.toggle('dirty', state.dirty); dot.title = state.dirty ? 'Unsaved changes' : 'All changes saved'; }
  $('view-live').classList.toggle('comparing', cmp);
  if (!state.dirty && draft) forgetDraft();
  const db = $('draft-banner'); if (db) { db.hidden = !(offered && !!offered.native === isNative() && shown && !cmp && !state.dirty); if (!db.hidden) offerDraft(offered); }
  renderEditTools();
}
/** Undo, Redo, Compare and the save buttons: what each can do right now. */
function renderEditTools() {
  const op = state.op || isBusy(), idle = live.attached && !op, cmp = !!state.compare, cur = state.current;
  const fresh = state.fresh ? freeSlot() : undefined;   // 00 New preset: Save goes to the first free slot, never over the preset that was playing
  const saved = state.fresh ? fresh !== undefined : cur != null && cur < PRESETS && (!!state.presets[cur] || stepsEmpty()), store = !!state.store;
  $('undo-edit').disabled = !idle || cmp || !live.canUndo;
  $('redo-edit').disabled = !idle || cmp || !live.canRedo;
  const bass = live.attached ? live.bassSwitches().length : 0, allBass = !!bass && live.allBass;
  $('all-bass').disabled = !idle || cmp || !bass;
  $('all-bass').textContent = allBass ? 'All GTR' : 'All BASS';
  $('all-bass').setAttribute('aria-pressed', allBass);
  $('compare-saved').setAttribute('aria-pressed', cmp);
  $('compare-saved').disabled = !idle || !store || !!state.fresh || !(cmp || (state.dirty && saved && !!state.presets[cur]));
  $('save-preset').disabled = !idle || !store || cmp || !saved || !!state.partial;
  $('save-preset').textContent = saved ? `Save to slot ${pad2((state.fresh ? fresh : cur) + 1)}` : 'Save to slot';
  $('save-as-go').disabled = !idle || !store || cmp;
  $('save-as-toggle').disabled = !store || cmp;
  if (cmp || !store || op) saveAsOpen(false);
  $('save-why').textContent = !store || !live.attached ? '' : op ? `Waiting for "${state.op || 'firmware'}" to finish.` : cmp ? '' : state.fresh && fresh === undefined ? 'All 60 slots are taken: use Save as to choose which one to replace.' : state.partial ? 'Quick save is off until you reload the preset or edit again.' : !saved ? 'No saved preset is playing. Use Save as…' : '';
}
function setLivePanel() {
  const on = live.attached;
  $('live-empty').hidden = on; $('live-panel').hidden = !on;
  renderDirty();
}
// Input and output level meters on the board's title line (level_meter.js): USB only, while nothing else is running.
const meters = new LevelMeters($('levels'));
const setlists = new SetlistView($('setlist-editor'), {
  confirm: (title, text, ok, opts) => ask(title, text, ok, opts), exclusive, error: message => notice(message), saved: () => toast('Songs and setlist saved. On the pedal: GLOBAL SETTINGS → DISPLAY → LIST → SETLIST, then turn PARA back from block 1.', 'ok'),
  removed: () => toast('Setlist removed from the pedal.', 'ok'),
  download: (text, name) => save(new TextEncoder().encode(text), name),
});
// The looper and the footswitch controller work together: B+C on the controller switch the looper's Loop mode.
let controller = null;
const looper = new LooperView($('looper'), {
  midiOut: () => controller?.gp5() || null,
  toast: (text, kind) => toast(text, kind),
  findController: async () => { await controller?.find(); looper.render(); },
  controllerReady: () => !!controller?.records,
  feet: () => controller?.feet() || null,
});
const metronome = new MetronomeView($('metronome'), { toast: (text, kind) => toast(text, kind) });
import('./di_player.js?v=1.18.19').then(m => m.mountDiPlayer($('di-player'), { toast: (text, kind) => toast(text, kind) })).catch(() => { $('di-player').hidden = true; });
// The one global tempo, tapped to the pedal when the "Send to pedal" option is on: on the pedal's own
// already-open MIDI output (the same one the editor and controller use, never a second connection), and
// only while a real pedal is connected -- in the demo (or with nothing connected) getOutput() is null and
// nothing is sent. attachPedalTapSender debounces each change ~400 ms and sends two CC 85 taps spaced
// exactly 60000/BPM ms; see web/tempo.js.
attachPedalTapSender(tempo, () => state.mode === 'frost' ? state.pedal?.out : null);
controller = new ControllerView($('controller'), {
  loop: { mode: () => looper.mode, running: () => looper.running, toggle: () => looper.toggleMode(), press: sw => looper.press(sw), release: sw => looper.release(sw), foot: (sw, down) => looper.foot(sw, down) },
  presets: () => state.presets,
  chain: () => live.chainState,
  gp5Out: () => state.mode === 'frost' ? state.pedal?.out : null,
  toast: (text, kind) => toast(text, kind),
  ask: (title, text, ok) => ask(title, text, ok),
  // The GP-5 footswitch light, as GLOBAL SETTINGS -> FOOTSWITCH stores it (bytes 24/25 of glb-0: choice + 1, 0 = default).
  ledColours: async () => {
    if (state.mode !== 'frost' || !state.store) return null;
    let group = null;
    const ok = await exclusive('Reading the footswitch light', async () => { group = await state.store.readGroup('glb', 0); }, async () => {});
    return ok ? { on: group?.[24] ? group[24] - 1 : 0, off: group?.[25] ? group[25] - 1 : 0 } : null;
  },
});
// The diagnostic report (About page, Controller page): the pedal, the controller and the looper as the page knows them.
const diagnosticHooks = {
  pedal: () => state.mode === 'frost' ? state.pedal : null, mode: () => state.mode,
  controller: () => controller?.diagnostic?.() ?? null,
  looper: () => ({ mode: looper.mode, running: looper.running, drums: !!looper.state?.drumMode, audio: !!looper.ctx }),
};
for (const id of ['diag-open', 'diag-open-controller']) { const b = $(id); if (b) b.onclick = () => openDiagnostic(diagnosticHooks, toast); }
// "Report a bug" (top bar, About page): versions, connection and browser for a GitHub issue; no preset names.
const bugHooks = { mode: () => state.mode, link: () => state.link, firmware: () => state.pedal ? firmwareVersion(p => state.pedal.ask(p)) : '' };
// The chain's INPUT end: GLOBAL SETTINGS -> AUDIO -> INSTRUMENT (input_panel.js), read from glb-0, set with CC 45 on channel 16.
const inputHooks = {
  connected: () => state.mode === 'frost' && !!state.store && !!state.pedal?.out,
  read: async () => { let group = null; const ok = await exclusive('Reading the input setting', async () => { group = await state.store.readGroup('glb', 0); }, async () => {}); return ok ? group : null; },
  send: bytes => state.pedal.out.send(bytes),
  device: () => state.pedal,
};
{ const b = $('chain-in'); if (b) { b.onclick = () => openInputPanel(inputHooks); b.onkeydown = e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); b.click(); } }; } }
for (const id of ['bug-open', 'bug-open-about']) { const b = $(id); if (b) b.onclick = () => openBugReport(bugHooks, { site: VERSION, toast, openDiagnostic: () => openDiagnostic(diagnosticHooks, toast) }); }
async function connect(link) {
  const ble = link === 'ble';   // anything else (a click event, nothing) is USB
  if (state.checking || state.mode === 'connecting') return;
  if (state.op || isBusy()) { toast('Wait until the running operation finishes.', 'bad'); return; }
  disconnect(); notice(''); state.mode = 'connecting'; showStatus(); updateButtons();
  try {
    const pedal = await (ble ? BlePedal : MidiPedal).connect(), files = new PedalFiles(p => pedal.ask(p));
    const who = await files.who();
    if (who?.firmware === 'frost-native') {
      pedal.close(); state.mode = 'off'; status('error', 'Native NAM firmware');
      notice('This pedal runs the experimental native NAM firmware. Its captures and cabinets have their own page: open native.html on this site.', { title: 'This pedal has its own page' });
      return;
    }
    if (who?.firmware === 'frost' && who.storage === 5) {   // test builds, whose captures and cabs were stored differently
      pedal.close(); state.mode = 'off'; status('error', 'Older 48 kHz test build');
      notice('This pedal runs an older test build of the 48 kHz firmware. Install the current one from the Firmware page. Captures and presets stay on the pedal.', { firmware: true, title: 'Update Frost to use the editor' });
      return;
    }
    if (!who || who.firmware !== 'frost') {
      pedal.close(); state.mode = 'off';
      status('error', who ? 'Frost not installed' : 'Frost not detected');
      notice(!who && ble ? 'The pedal did not answer over Bluetooth. Check that it runs Frost with SYSTEM > BLUETOOTH on, close other apps connected to it, then try again.' : who
        ? 'This pedal is not running Frost. Open Firmware to install it, then return here to connect the editor. Nothing is installed until you confirm.'
        : 'The pedal did not answer the Frost editor. Still using Valeton stock firmware? Open Firmware to install Frost first. If Frost is already installed, check power and USB, close other pedal editors, then reconnect.',
        { firmware: true, title: who ? 'Install Frost to use the editor' : 'Need help connecting?' });
      if (who) go('firmware');
      return;
    }
    pedal.onlost = () => lost();
    // Bluetooth: a link that drops by itself is opened again (ble.js); meanwhile the requests wait and are retried.
    pedal.onreconnecting = () => { state.reconnecting = true; showStatus(); };
    pedal.onresumed = () => { state.reconnecting = false; showStatus(); toast('Bluetooth connection back.', 'ok'); };
    state.link = ble ? 'ble' : 'usb';
    Object.assign(state, { pedal, files, store: who.storage >= 2 ? new Store(files, who.storage) : null, mode: 'frost', dirty: false });
    showStatus(); toast('Connected to the GP-5.', 'ok');
    if (state.store) await state.store.migrate();
    if (!(await live.attach(p => pedal.ask(p), { native: state.store?.native }))) notice('This Frost version has no live editing yet (needs 31y18 or later). Install the latest Frost from the Firmware page.');
    else if (!ble) meters.start(p => pedal.ask(p), () => state.pedal === pedal && !state.op && !isBusy() && !live.paused && !state.reconnecting && document.visibilityState === 'visible');
    setLivePanel();
    await refreshAll();
  } catch (e) {
    disconnect(); status('error', 'Connection failed'); notice(e.message || String(e));
  } finally { if (state.mode === 'connecting') state.mode = 'off'; showStatus(); updateButtons(); }
}
function disconnect() {
  meters.stop(); live.detach(); if (state.pedal) state.pedal.close();
  for (const kind of ['amps', 'cabs']) {
    delete importTargets[kind]; delete uploadedTargets[kind]; $(libraryPrefix(kind) + '-result').hidden = true;
  }
  state.compare = null; live.locked = false;
  Object.assign(state, { pedal: null, files: null, store: null, mode: 'off', reconnecting: false, detectedFrost: false, models: {}, cabs: {}, presets: {}, dirty: false });
  nativeLibrary.reset(); showLibrary();
  setlists.attach(null, {}); setLivePanel(); renderLists(); updateButtons();
}
function lost() {
  if (state.mode !== 'frost' || state.op === 'firmware') return;
  const wasBusy = state.op; disconnect(); status('error', 'Pedal disconnected'); showStatus();
  // the status pill already says the pedal is disconnected: a red notice only when a transfer was cut short
  if (wasBusy) notice(`The pedal stopped answering during "${wasBusy}". The transfer did not finish: reconnect and try again.`);
}
async function demo(open = true) {
  if (state.op || isBusy()) return;
  disconnect(); notice('');
  await useCatalog(false); const catalog = await loadCatalog(); wholeCatalog(catalog);
  const store = new DemoStore(catalog), sim = simulatedPedal(catalog, store);
  state.mode = 'demo'; state.store = store;   // presets in memory only (demo_store.js): the preset header, list and Save work, nothing reaches a pedal
  await live.attach(q => sim.ask(q));
  await refreshAll();
  setLivePanel(); renderLists(); showStatus(); updateButtons(); if (open) go('live');
  toast('Demo: a simulated pedal. Presets stay in this page only; nothing is sent to a real GP-5.');
}
$('connect').onclick = () => connect(state.mode === 'frost' ? state.link : 'usb');   // Reconnect keeps the link
for (const b of document.querySelectorAll('[data-connect-ble]')) b.onclick = () => connect('ble');
document.querySelector('[data-connect]').onclick = connect;
$('demo').onclick = () => demo();

/** Run a device operation exclusively: other writes, connect and firmware installs wait for it. */
/** refresh: what to read back afterwards (default everything; preset work reads only the presets). */
async function exclusive(what, fn, refresh = refreshAll) {
  if (state.op || isBusy()) { toast('Another operation is running. Wait until it finishes.', 'bad'); return false; }
  state.op = what; const settling = live.pause(true); showStatus(); updateButtons();
  await Promise.all([Promise.resolve(settling).catch(() => {}), meters.settle()]);
  try { await fn(); return true; }
  catch (e) { notice(`${what} failed: ${e.message || e}`); toast(`${what} failed.`, 'bad'); return false; }
  finally { state.op = null; live.pause(false); showStatus(); if (state.store) await refresh(); updateButtons(); }
}

initFirmware({
  blocked: () => state.op ? `Wait until "${state.op}" finishes before installing firmware.` : null,
  confirm: (title, text, ok) => ask(title, text, ok),
  before: async () => { disconnect(); state.op = 'firmware'; showStatus(); updateButtons(); },
  after: async mode => { if (mode) setTimeout(connect, 2500); },
  done: (ok, text) => { state.op = null; showStatus(); updateButtons(); toast(text, ok ? 'ok' : 'bad'); },
});

async function refreshAll() {
  if (!state.store) { renderLists(); return; }
  try {
    const { models } = await state.store.amps(); state.models = models;
    state.cabs = await state.store.irs();
    state.presets = await state.store.presets();
    try { state.current = (await live.live?.presetStatus())?.current; } catch { state.current = null; }
    await attachSetlists();
    shareUsage();
  } catch (e) { notice('Could not read the pedal: ' + (e.message || e)); }
  renderLists();
}
/** The opt-in, anonymous, at most weekly usage report (telemetry.js), after a pedal's presets are read; off while
 * TELEMETRY_URL is empty, never in the demo. */
function shareUsage() {
  const pedal = state.pedal;
  if (state.mode !== 'frost' || !pedal) return;
  loadCatalog().then(catalog => reportUsage({ storage: localStorage, confirm: ask, pedalAsk: p => pedal.ask(p), catalog, records: state.presets?.records, store: state.store, site: VERSION })).catch(() => {});
}
/** The setlist editor reads the pedal's storage: never in the demo (it only learns the preset names). */
const attachSetlists = () => setlists.attach(state.mode === 'demo' ? null : state.store, state.presets);
const hardware = () => state.mode === 'frost' && !!state.store;
function renderLists() { renderAmps(); if (nativeStore()) nativeLibrary.show(state.models); showLibrary(); renderCabs(); renderPresets(); fillSlots(); fillPresetSlots(); renderPresetNav(); }
// beta.12: preset work reads back only the presets (the AMP and cabinet groups are
// most of the storage and took seconds to read after every move).
async function refreshPresets() {
  if (!state.store) { renderLists(); return; }
  try {
    state.presets = await state.store.presets();
    await readCurrent();
    await attachSetlists();
  } catch (e) { notice('Could not read the pedal: ' + (e.message || e)); }
  renderPresets(); fillPresetSlots(); renderPresetNav();
}
async function readCurrent() { try { state.current = (await live.live?.presetStatus())?.current; } catch { state.current = null; } }
async function refreshCurrent() {
  const was = state.current; await readCurrent();
  if (state.compare && state.current != null && state.compare.index !== state.current) { dropCompare(); updateButtons(); }   // the pedal moved to another preset: the comparison is over
  if (was != null && state.current != null && state.current !== was) { const lost = state.dirty ? takeDraft() : null; dropCompare(); state.dirty = false; clearPartial(); live.clearHistory?.(); renderDirty(); if (lost) offerDraft(lost); }   // another preset is playing: the old edits are not its edits (kept to restore)
  if (state.current !== was) { renderPresets(); fillPresetSlots(); renderPresetNav(); }
}
/** The pedal's own refusal popup, mirrored (slot_editor.h popup: CHAIN TOO BIG / DSP LIMIT). */
let limitTimer = null;
function limitPopup(kind) {
  const p = $('limit-popup');
  $('limit-title').textContent = kind === 1 ? 'CHAIN TOO BIG' : 'DSP LIMIT';
  $('limit-text').textContent = kind === 1 ? "These effects do not fit together in the pedal's effect memory. Remove an effect or choose a smaller one."
    : 'Together these effects would overload the audio processor. Remove an effect or choose a lighter one. The block stays as it was.';
  p.hidden = false; clearTimeout(limitTimer); limitTimer = setTimeout(() => { p.hidden = true; }, 4000);
}
$('limit-close').onclick = () => { clearTimeout(limitTimer); $('limit-popup').hidden = true; };

// ---------- shared list rendering ----------
const offlineText = () => state.mode === 'demo' ? 'The demo has no AMP models or cabinets. Connect a pedal running Frost to see them.' : 'Connect a pedal running Frost to see what is on it.';
function list(ul, rows, empty) {
  ul.textContent = '';
  if (!rows.length) { const li = document.createElement('li'); li.className = 'empty'; li.textContent = empty; ul.appendChild(li); return; }
  for (const { tag, name, sub, buttons, current, own } of rows) {   // own: the name is one the user chose
    const li = document.createElement('li'); if (current) { li.className = 'current'; li.setAttribute('aria-current', 'true'); }
    const icon = document.createElement('div'); icon.className = 'libicon'; icon.textContent = tag;
    const info = document.createElement('div'); info.className = 'info';
    const b = keepName(document.createElement('b'), own); b.textContent = name; const s = document.createElement('small'); s.textContent = sub;
    info.append(b, s);
    const btns = document.createElement('div'); btns.className = 'btns';
    for (const [label, cls, fn, aria, off] of buttons) {
      const btn = document.createElement('button'); btn.className = 'btn small ' + (cls || 'ghost'); btn.textContent = label;
      if (off) btn.dataset.off = '1';   // permanently unavailable here (e.g. ↑ on the first row): keeps the column layout
      btn.disabled = !!state.op || !!off;
      if (aria) btn.setAttribute('aria-label', aria);
      btn.onclick = fn; btns.appendChild(btn);
    }
    li.append(icon, info, btns); ul.appendChild(li);
  }
}

// ---------- AMP models ----------
const nativeLibrary = new NativeLibrary($('models-native'), {
  store: () => nativeStore() ? state.store : null, busy: () => !!state.op || isBusy(), exclusive: (what, fn) => exclusive(what, fn), ask, toast, list,
  target: () => captureImportTarget('amps'),
  use: async (target, number) => {
    if (state.op || isBusy()) { toast('Wait for the current operation to finish.', 'bad'); return; }
    try { await useLibraryFile(live, target, 'amps', number); go('live'); }
    catch (e) { toast(e.message || 'Could not select that file. Try again in the Editor.', 'bad'); }
  },
});
const libraryPrefix = kind => kind === 'amps' ? 'amp' : 'cab';
const importTargets = {}, uploadedTargets = {};
for (const kind of ['amps', 'cabs']) {
  const prefix = libraryPrefix(kind);
  $('models-tab-' + kind).onclick = () => go('models/' + kind);
  $(prefix + '-add').onclick = () => openImport(kind);
  $(prefix + '-close').onclick = () => {
    $(prefix + '-import').hidden = true; $(prefix + '-add').setAttribute('aria-expanded', 'false'); $(prefix + '-add').focus();
  };
  $(prefix + '-search').oninput = () => kind === 'amps' ? renderAmps() : renderCabs();
}
for (const button of document.querySelectorAll('[data-editor]')) button.onclick = () => go('live');
function captureImportTarget(kind, slot = live.selected) {
  const types = live.chainState?.types; if (!live.attached || !types) return null;
  return types[slot] === (kind === 'amps' ? 33 : 3) ? { session: live.live, slot } : null;
}
function openImport(kind, slot) {
  if (nativeStore() && kind !== 'cabs') { go('models/amps'); nativeLibrary.open(captureImportTarget(kind, slot)); return; }
  importTargets[kind] = captureImportTarget(kind, slot);
  go('models/' + kind);
  const prefix = libraryPrefix(kind);
  $(prefix + '-import').hidden = false; $(prefix + '-add').setAttribute('aria-expanded', 'true');
  $(prefix + '-file').focus();
}
function uploaded(kind, number, label) {
  const prefix = libraryPrefix(kind), target = importTargets[kind] || captureImportTarget(kind);
  uploadedTargets[kind] = { target, number };
  $(prefix + '-result').hidden = false;
  $(prefix + '-result-name').textContent = `${label} · ${kind === 'amps' ? 'MODEL' : 'CAB'} ${pad2(number)} is ready`;
  $(prefix + '-use').hidden = !target;
  $(prefix + '-use').onclick = () => useUploaded(kind);
  $(prefix + '-import').hidden = true; $(prefix + '-add').setAttribute('aria-expanded', 'false');
  $(prefix + '-result').scrollIntoView({ block: 'nearest' });
}
async function useUploaded(kind) {
  const { target, number } = uploadedTargets[kind] || {};
  if (state.op || isBusy()) { toast('Wait for the current operation to finish.', 'bad'); return; }
  try { await useLibraryFile(live, target, kind, number); go('live'); }
  catch (e) { toast(e.message || 'Could not select that file. Try again in the Editor.', 'bad'); }
}
async function takeLibraryFiles(files) {
  $('view-models').classList.remove('over');
  if (nativeStore()) {   // captures go to their own list; cabinets on as with regular Frost
    if (files.some(f => /\.fcm$/i.test(f.name))) toast('Frost models (.fcm) are for the regular firmware. Load the original .nam capture instead.', 'bad');
    const captures = files.filter(f => /\.nam$/i.test(f.name)), rest = files.filter(f => !/\.(nam|fcm)$/i.test(f.name));
    if (captures.length) {
      if ($('view-models').hidden || libraryKind !== 'amps') go('models/amps');
      await nativeLibrary.take(captures);
      const cabinets = rest.filter(f => /\.wav$/i.test(f.name));
      if (cabinets.length) await writeCabBatch(cabinets);
      if (rest.length > cabinets.length) toast(`${rest.length - cabinets.length} other file${rest.length - cabinets.length > 1 ? 's' : ''} skipped.`, 'bad');
      return;
    }
    files = rest; if (!files.length) return;
  }
  const nams = files.filter(f => /\.nam$/i.test(f.name));
  const fcms = files.filter(f => /\.fcm$/i.test(f.name));
  const wavs = files.filter(f => /\.wav$/i.test(f.name));
  // Several captures, a capture added while one converts, or any capture while a queue is shown go to the
  // conversion queue (converted one at a time after Start conversion). Ready-made .fcm models join it as
  // done and are then written together to the next free MODEL numbers (never replacing an occupied one).
  // Cabinet .wavs (several at once, or mixed with the above) are converted and written the same way, to the
  // next free CAB numbers.
  if (nams.length > 1 || fcms.length || wavs.length > 1 || (nams.length && (wavs.length || state.worker || queue.length))) {
    if ($('view-models').hidden || libraryKind !== (fcms.length || nams.length ? 'amps' : 'cabs') || $(libraryPrefix(fcms.length || nams.length ? 'amps' : 'cabs') + '-import').hidden) openImport(fcms.length || nams.length ? 'amps' : 'cabs');
    if (nams.length) { try { await queueNams(nams); } catch (e) { toast(e.message || 'Could not read those files.', 'bad'); } }
    const { namCabFlag } = await import('./converter/nam.js');
    const fresh = [];
    for (const f of fcms) {
      const it = { file: f.name, name: f.name.replace(/\.fcm$/i, '').slice(0, 15), status: 'done' };
      try { const r = new Uint8Array(await f.arrayBuffer()); checkRecord(r);
        it.cabFlag = namCabFlag(null, f.name);
        if (it.cabFlag === 'needs' && !recordLabel(r).endsWith('*')) {   // star the stored label (re-CRC'd) so the pedal shows it too
          const label = starName(recordLabel(r), 'needs');
          r.fill(0, 0, 16); r.set(new TextEncoder().encode(label), 0);
          new DataView(r.buffer, r.byteOffset, r.length).setUint32(396, crc32(r.subarray(0, 396)), true);
          checkRecord(r);
        }
        Object.assign(it, { record: r, name: recordLabel(r) }); fresh.push(it); }
      catch (e) { Object.assign(it, { status: 'failed', error: e.message || 'not a readable Frost model' }); }
      queue.push(it);
    }
    if (fcms.length) renderQueue();
    if (wavs.length) await writeCabBatch(wavs);
    const skipped = files.length - nams.length - fcms.length - wavs.length;
    if (skipped) toast(`${skipped} other file${skipped > 1 ? 's' : ''} skipped.`, 'bad');
    if (fresh.length && hardware()) writeQueued(fresh);
    else if (fresh.length) toast(`${fresh.length} model${fresh.length > 1 ? 's' : ''} ready in the queue: connect the pedal to write ${fresh.length > 1 ? 'them' : 'it'} to a free MODEL number.`);
    return;
  }
  const file = files[0];
  if (files.length > 1) toast(`Only ${file.name} was added. Add cabinet .wav files one at a time.`, 'bad');
  if (state.op || isBusy()) { toast('Wait for the current operation to finish.', 'bad'); return; }
  try {
    const kind = fileKind(file.name);
    if ($('view-models').hidden || libraryKind !== kind || $(libraryPrefix(kind) + '-import').hidden) openImport(kind);
    await (kind === 'amps' ? takeAmpFile(file) : takeCabFile(file));
  } catch (e) { toast(e.message || 'Could not read that file.', 'bad'); }
}
dropZone($('view-models'), $('model-file'), takeLibraryFiles);
$('model-import').onclick = () => $('model-file').click();
/** A file-name-safe lower-case slug, e.g. "Plexi Crunch!" -> "plexi-crunch". */
const slug = (name, none) => (name || '').replace(/[^A-Za-z0-9]+/g, '-').replace(/^-|-$/g, '').toLowerCase() || none;
/** Read one stored AMP model or cabinet from the pedal and save it as a file. */
function downloadStored(what, read, bytes, file) {
  return exclusive(`Downloading ${what}`, async () => {
    const r = await read(); if (!r) throw new Error(`${what} could not be read`);
    save(bytes(r), file(recordLabel(r))); toast(`${what} downloaded.`, 'ok');
  }, async () => {});
}
async function renameStored(kind, index) {
  const store = state.store, entry = (kind === 'amp' ? state.models : state.cabs)[index];
  if (!store || !entry || state.op || isBusy()) return;
  const what = `${kind === 'amp' ? 'MODEL' : 'CAB'} ${pad2(index + (kind === 'ir' ? 1 : 0))}`;
  const name = await ask(`Rename ${what}`, 'Change the name stored on the pedal. The slot number and sound stay the same.', 'Save', {
    input: { label: 'Name (up to 15 characters)', value: entry.label || '', maxLength: 15,
      validate: value => { try { assetName(value); return ''; } catch (e) { return e.message; } } },
  });
  if (name == null || assetName(name) === entry.label) return;
  if (state.store !== store) { toast('The pedal connection changed. Reopen Rename to try again.', 'bad'); return; }
  if (await exclusive(`Renaming ${what}`, () => kind === 'amp' ? store.ampRename(index, name, entry.crc) : store.irRename(index, name, entry.crc)))
    toast(`${what} renamed to "${assetName(name)}".`, 'ok');
}
function renderAmps() {
  const all = Object.keys(state.models), idx = matchingSlots(state.models, $('amp-search').value);
  list($('amp-list'), idx.map(i => ({ tag: pad2(i), name: state.models[i].label || '(no name)', own: !!state.models[i].label, sub: `MODEL ${pad2(i)}`, buttons: [
    ['Rename', 'ghost', () => renameStored('amp', i), `Rename MODEL ${pad2(i)}`],
    ['Download', 'ghost', () => downloadStored(`MODEL ${pad2(i)}`, () => state.store.ampGet(i), r => r, l => `model-${pad2(i)}-${slug(l, 'amp')}.fcm`), `Download MODEL ${pad2(i)} as an .fcm file`],
    ['Remove', 'danger', async () => {
    if (await ask(`Remove MODEL ${pad2(i)}?`, `"${state.models[i].label}" is deleted from the pedal. An AMP block set to it plays the default model.`, 'Remove', { danger: true }))
      if (await exclusive(`Removing MODEL ${pad2(i)}`, () => state.store.ampRemove(i))) toast(`MODEL ${pad2(i)} removed.`, 'ok');
  }, `Remove MODEL ${pad2(i)}`]] })), hardware() ? (all.length ? 'No matching models.' : 'No amp models yet. Choose Add model to import one.') : offlineText());
  $('amps-summary').textContent = hardware() ? `${all.length} of 63 used · MODEL 00 is the built-in amp` : state.mode === 'demo' ? 'Not in the demo' : 'Not connected';
}
/** The MODEL/CAB number the user chose for the file being added (null: none, so the first free one is offered).
 *  Cleared for every new file and after each write, so the next single upload never defaults to replacing
 *  the one just written. */
const slotPicked = { amp: null, cab: null };
const slotRange = kind => kind === 'amp' ? { n: 64, first: 1, used: state.models, what: 'MODEL', num: i => pad2(i) }
  : { n: state.store?.irSlots ?? 63, first: 0, used: state.cabs, what: 'CAB', num: i => pad2(i + 1) };
function fillSlots() {
  for (const kind of ['amp', 'cab']) {
    const { n, first, used, num } = slotRange(kind), sel = $(kind + '-slot'); sel.textContent = '';
    for (let i = first; i < n; i++) sel.add(new Option(`${num(i)}${used[i] ? ' — replaces ' + used[i].label : ' — free'}`, i));
    sel.value = String(suggestedSlot(used, n, first, slotPicked[kind]));
    slotNote(kind);
  }
}
/** Under the number: says so plainly when writing there replaces a stored model or cabinet. */
function slotNote(kind) {
  const { n, first, used, what, num } = slotRange(kind), i = Number($(kind + '-slot').value), old = used[i], note = $(kind + '-slot-note');
  note.hidden = !old;
  if (!old) { note.textContent = ''; return; }
  note.textContent = used[suggestedSlot(used, n, first)]
    ? `Every ${what} number is taken: writing replaces "${old.label}" in ${what} ${num(i)}.`
    : `${what} ${num(i)} holds "${old.label}": writing replaces it. Choose a free number to keep it.`;
}
for (const kind of ['amp', 'cab']) $(kind + '-slot').onchange = () => { slotPicked[kind] = Number($(kind + '-slot').value); slotNote(kind); };
function dropZone(zone, input, take) {
  for (const ev of ['dragenter', 'dragover']) zone.addEventListener(ev, e => { e.preventDefault(); zone.classList.add('over'); });
  for (const ev of ['dragleave', 'drop']) zone.addEventListener(ev, e => { e.preventDefault(); zone.classList.remove('over'); });
  zone.addEventListener('drop', e => { e.stopPropagation(); const files = [...e.dataTransfer.files]; if (files.length) take(files); });
  input.onchange = e => { const files = [...e.target.files]; e.target.value = ''; if (files.length) take(files); };
}
async function takeAmpFile(f) {
  if (state.worker && !queueBusy()) { toast('A conversion is running. Cancel it first.', 'bad'); return; }
  state.record = null; state.nam = null; state.converted = false; $('amp-quality').hidden = true; $('amp-progress').hidden = true; $('amp-level').hidden = true;
  slotPicked.amp = null; fillSlots();   // a new file: offer the first free MODEL again
  $('amp-dropname').textContent = f.name;
  const info = $('amp-info'); info.hidden = false;
  try {
    if (/\.fcm$/i.test(f.name)) {
      const r = new Uint8Array(await f.arrayBuffer()); checkRecord(r);
      state.record = r; $('amp-name').value = recordLabel(r); info.textContent = `${f.name}: ready-made AMP model, ready to write.`;
    } else if (/\.nam$/i.test(f.name)) {
      const json = JSON.parse(await f.text()), { loadNam, namCabFlag } = await import('./converter/nam.js'), { info: m, sampleRate } = loadNam(json);
      state.nam = json; $('amp-name').value = f.name.replace(/\.nam$/i, '').slice(0, 15).toUpperCase();
      const cabFlag = namCabFlag(json, f.name); state.cabFlag = cabFlag;
      info.textContent = `${f.name}: NAM A2 capture, ${m.layers} layers, ${sampleRate / 1000} kHz${cabFlag === 'needs' ? ' · needs a cab after it' : cabFlag === 'included' ? ' · cab included in the capture' : ''}. Press Convert.`;
    } else throw new Error(`${f.name} is not a .nam or .fcm file.`);
  } catch (e) {
    info.textContent = e instanceof SyntaxError ? `${f.name} is not a readable NAM file.` : e.message || 'Not a readable NAM file.';
    toast('That file cannot be used.', 'bad');
  }
  updateButtons();
}
dropZone($('amp-drop'), $('amp-file'), takeLibraryFiles);
$('amp-name').oninput = () => { $('amp-name').value = $('amp-name').value.replace(/[^\x20-\x7e]/g, ''); };
/** Converts one NAM capture in a worker (one conversion at a time: state.worker). Resolves with
 *  { record, quality }; state.stopConversion() rejects it with an error marked cancelled. */
function convertNam(nam, name, { progress = () => {}, info = () => {} } = {}) {
  const workers = Math.max(1, Math.min(4, (navigator.hardwareConcurrency || 4) - 1));
  const w = new Worker(new URL('./convert_worker.js?v=1.18.19', import.meta.url), { type: 'module' });
  const t = state.train, trainAudio = t ? { x: Float32Array.from(t.x), rate: t.rate } : null;
  const cabIr = state.bakeCab ? Float32Array.from(state.bakeCab.h) : null;
  return new Promise((resolve, reject) => {
    const end = (err, value) => {
      if (state.worker !== w) return;
      state.worker = null; state.stopConversion = null; w.terminate(); updateButtons();
      if (err) reject(err); else resolve(value);
    };
    state.worker = w; state.stopConversion = () => end(Object.assign(new Error('Conversion cancelled.'), { cancelled: true }));
    w.onmessage = e => {
      const m = e.data;
      if (m.type === 'info' && m.info?.input) info(m.info.input);
      else if (m.type === 'progress') progress(m.stage === 'teacher' ? 'Rendering the capture' : 'Fitting the model', m.stage === 'teacher' ? 0.35 * m.value : m.stage === 'baseline' ? 0.37 : 0.4 + 0.52 * m.value);
      else if (m.type === 'done') end(null, { record: new Uint8Array(m.record), quality: m.quality, baked: !!cabIr });
      else if (m.type === 'error') end(new Error(m.text));
    };
    w.onerror = e => end(new Error(e.message || 'worker error'));
    w.postMessage({ nam, name, workers, trainAudio, cabIr }, [trainAudio?.x.buffer, cabIr?.buffer].filter(Boolean)); updateButtons();
  });
}
$('amp-convert').onclick = async () => {
  if (!state.nam || state.worker) return;
  const name = starName(($('amp-name').value || 'AMP').slice(0, 15), state.bakeCab ? 'baked' : state.cabFlag);
  if (state.bakeCab && state.cabFlag === 'included') toast('This capture already includes a cabinet: baking adds a second one.', 'bad');
  const t0 = performance.now(), prog = (s, v) => { $('amp-progress').hidden = false; $('amp-bar').style.width = `${Math.round(100 * v)}%`; $('amp-stage').textContent = `${s} · ${Math.round((performance.now() - t0) / 1000)} s`; };
  prog('Starting', 0);
  try {
    const m = await convertNam(state.nam, name, { progress: prog, info: c => {
      $('amp-info').textContent += c.applied ? ` Input level matched to the GP-5 (capture calibrated at +${c.captureDbu} dBu: ${c.db >= 0 ? '+' : ''}${c.db.toFixed(1)} dB).` : ' The capture has no input calibration, so it is used at its own level.';
    } });
    state.record = m.record; state.converted = true; prog('Done', 1);
    $('amp-quality').hidden = false; $('amp-quality').textContent = m.baked
      ? `Difference from the capture through the cabinet: ${m.quality.mel_db.toFixed(2)} dB (lower is closer; 1.5–3 dB sounds very similar).`
      : `Difference from the capture: ${m.quality.mel_db.toFixed(2)} dB (lower is closer; 1.5–3 dB sounds very similar).`;
    toast('Conversion finished. Write it to the pedal when ready.', 'ok');
  } catch (e) {
    if (!e.cancelled) notice('Conversion failed: ' + e.message);
    $('amp-progress').hidden = true;
  }
  updateButtons(); pumpQueue();
};

// ---------- conversion queue: several NAM captures converted one by one ----------
const asciiName = (file, ext) => file.replace(ext, '').replace(/[^\x20-\x7e]/g, '').trim().slice(0, 15).toUpperCase() || 'AMP';
/** A capture that needs a cabinet carries '*' at the end of its stored name, so it can be told apart
 *  in the lists and on the pedal's own screen (the name is what the pedal shows for the model). */
const starName = (name, flag) => flag === 'needs' && !name.endsWith('*') ? (name.length >= 15 ? name.slice(0, 14) + '*' : name + '*') : name;
async function queueNams(files) {
  const { loadNam, namCabFlag } = await import('./converter/nam.js');
  // A capture already waiting in the form joins the queue first, so captures convert in the order they came.
  if (state.nam && !state.record && !state.worker) {
    queue.push({ file: $('amp-dropname').textContent, name: ($('amp-name').value || 'AMP').slice(0, 15), nam: state.nam, status: 'waiting', cabFlag: namCabFlag(state.nam, $('amp-dropname').textContent) });
    state.nam = null; $('amp-info').hidden = true; $('amp-dropname').textContent = 'Drop .nam or .fcm files';
  }
  let added = 0;
  for (const f of files) {
    const it = { file: f.name, name: asciiName(f.name, /\.nam$/i), status: 'waiting' };
    try { const json = JSON.parse(await f.text()); loadNam(json); it.nam = json; it.cabFlag = namCabFlag(json, f.name); added++; }
    catch (e) { Object.assign(it, { status: 'failed', error: e instanceof SyntaxError ? 'not a readable NAM file' : e.message || 'not a readable NAM file' }); }
    queue.push(it);
  }
  renderQueue();
  if (added) toast(added === 1 ? '1 capture added to the conversion queue.' : `${added} captures added to the conversion queue.`, 'ok');
  if (added < files.length) toast(`${files.length - added} of the files cannot be converted. See the queue.`, 'bad');
  pumpQueue();   // only while the queue runs: otherwise the captures wait for Start conversion
}
async function pumpQueue() {
  if (!queueRun || state.worker) return;
  const it = queue.find(q => q.status === 'waiting'); if (!it) { queueRun = false; updateButtons(); return; }
  const t0 = performance.now();
  Object.assign(it, { status: 'converting', stage: 'Starting', value: 0, secs: 0 }); renderQueue();
  let cancelled = false;
  try {
    it.name = it.name.trim() || asciiName(it.file, /\.nam$/i);
    const r = await convertNam(it.nam, starName(it.name, state.bakeCab ? 'baked' : it.cabFlag), { progress: (stage, value) => { Object.assign(it, { stage, value, secs: Math.round((performance.now() - t0) / 1000) }); queueProgress(it); } });
    Object.assign(it, r, { status: 'done', nam: null });
  } catch (e) {
    cancelled = !!e.cancelled;
    if (!cancelled) Object.assign(it, { status: 'failed', error: e.message || 'conversion failed', nam: null });
  }
  renderQueue();
  if (queue.some(q => q.status === 'waiting')) pumpQueue();
  else if (!state.worker) {
    queueRun = false; updateButtons();
    const ready = queue.filter(q => q.status === 'done').length;
    if (!cancelled) toast(ready ? `Conversion queue finished: ${ready} ready. Write them to the pedal or download them.` : 'Conversion queue finished.', ready ? 'ok' : '');
  }
}
function queueText(it, n) {
  const cab = it.baked ? ' · cab baked in' : it.cabFlag === 'needs' ? ' · needs cab' : it.cabFlag === 'included' ? ' · cab included' : '';
  if (it.status === 'waiting') return [String(n + 1), `${it.file} · waiting${cab}`];
  if (it.status === 'converting') return [`${Math.round(100 * it.value)}%`, `${it.stage} · ${it.secs} s`];
  if (it.status === 'done') return ['✓', (it.quality ? `Converted · ${it.quality.mel_db.toFixed(2)} dB from the capture` : 'Ready-made Frost model') + cab];
  if (it.status === 'written') return [pad2(it.model), `Written as MODEL ${pad2(it.model)}`];
  return ['!', `${it.file}: ${it.error}`];
}
function queueProgress(it) {
  const el = it.el; if (!el) return;
  const [tag, sub] = queueText(it, queue.indexOf(it));
  el.icon.textContent = tag; el.sub.textContent = sub; if (el.bar) el.bar.style.width = `${Math.round(100 * it.value)}%`;
}
function renderQueue() {
  // A name being typed keeps its focus and caret when the list is rebuilt (a conversion finishing meanwhile).
  const a = document.activeElement, typing = queue.find(q => q.el?.name && q.el.name === a), caret = typing && [a.selectionStart, a.selectionEnd];
  const ul = $('amp-queue-list'); ul.textContent = ''; $('amp-queue').hidden = !queue.length;
  for (const [n, it] of queue.entries()) {
    const li = document.createElement('li'); li.className = 'q-' + it.status;
    const icon = document.createElement('div'); icon.className = 'libicon';
    const info = document.createElement('div'); info.className = 'info';
    const sub = document.createElement('small');
    it.el = { icon, sub };
    if (it.status === 'waiting') {   // the name is stored in the model, so it can be changed until conversion starts
      const input = it.el.name = document.createElement('input');
      Object.assign(input, { className: 'qname', maxLength: 15, value: it.name, autocomplete: 'off', spellcheck: false, placeholder: 'e.g. MY CRUNCH' });
      input.setAttribute('aria-label', `Name for ${it.file}`);
      input.oninput = () => { input.value = input.value.replace(/[^\x20-\x7e]/g, ''); it.name = input.value; };
      input.onchange = () => { it.name = input.value.trim() || asciiName(it.file, /\.nam$/i); input.value = it.name; };
      input.onkeydown = e => { if (e.key === 'Enter') input.blur(); };
      info.append(input, sub);
    } else { const b = keepName(document.createElement('b')); b.textContent = it.name; info.append(b, sub); }
    if (it.status === 'converting') { const m = document.createElement('div'); m.className = 'meter'; it.el.bar = document.createElement('i'); m.appendChild(it.el.bar); info.appendChild(m); }
    const btns = document.createElement('div'); btns.className = 'btns';
    const button = (label, cls, fn, aria) => { const x = document.createElement('button'); x.className = 'btn small ' + cls; x.textContent = label; x.setAttribute('aria-label', aria); x.onclick = fn; btns.appendChild(x); return x; };
    if (it.status === 'done') it.el.write = button('Write', 'primary', () => writeQueued([it]), `Write ${it.name} to the pedal`);
    if (it.record) button('Download', 'ghost', () => { downloadQueued(it); }, `Download ${it.name} as an .fcm file`);
    button(it.status === 'converting' ? 'Cancel' : 'Remove', 'ghost', () => removeQueued(it), `${it.status === 'converting' ? 'Cancel' : 'Remove'} ${it.name}`);
    li.append(icon, info, btns); ul.appendChild(li); queueProgress(it);
  }
  if (typing?.el?.name) { typing.el.name.focus(); typing.el.name.setSelectionRange(...caret); }
  const count = s => queue.filter(q => q.status === s).length, left = count('waiting') + count('converting');
  $('amp-queue-summary').textContent = !left ? `All ${queue.length} finished`
    : queueRun ? `${queue.length - left} of ${queue.length} finished`
    : `${left} waiting · rename them and choose training audio above if you want, then start`;
  updateButtons();
}
function queueButtons(hw, op, offline) {
  const ready = queue.filter(q => q.status === 'done');
  for (const it of ready) if (it.el?.write) it.el.write.disabled = !hw || !!op;
  $('amp-queue-write').hidden = !ready.length; $('amp-queue-write').disabled = !hw || !!op;
  const waiting = queue.some(q => q.status === 'waiting'), records = queue.filter(q => q.record).length;
  $('amp-queue-start').hidden = queueRun || !waiting;
  $('amp-queue-start').textContent = queue.some(q => q.record || q.status === 'failed') ? 'Convert the rest' : 'Start conversion';
  $('amp-queue-download').hidden = !records;
  $('amp-queue-download').textContent = records === 1 ? 'Download .fcm' : `Download all ${records} .fcm`;
  // Once the queue is done, downloading is the main action when nothing can be written now.
  $('amp-queue-download').className = 'btn small ' + (!queueRun && !waiting && (!hw || !ready.length) ? 'primary' : 'ghost');
  $('amp-queue-why').textContent = !ready.length ? '' : !hw ? offline : op ? `Waiting for "${op}" to finish.` : '';
}
async function downloadQueued(it) { save(await outRecord(it.record), `${slug(recordLabel(it.record), 'amp')}.fcm`); it.saved = true; showLevel([it.record]); }
async function writeQueued(items) {
  const free = [...Array(63).keys()].map(i => i + 1).filter(i => !state.models[i]);
  if (!free.length) { toast('No free MODEL numbers. Remove a model first.', 'bad'); return; }
  const go = items.slice(0, free.length), slots = free.slice(0, go.length), first = recordLabel(go[0].record);
  const left = items.length - go.length;
  const ok = go.length === 1
    ? await ask(`Write MODEL ${pad2(slots[0])}?`, `"${first}" is written to the pedal as MODEL ${pad2(slots[0])}.` + (left ? ` ${left} more stay in the queue: there are no more free MODEL numbers.` : ''), 'Write')
    : await ask(`Write ${go.length} models?`, `They are written to the free MODEL numbers ${slots.map(pad2).join(', ')}.` + (left ? ` ${left} more stay in the queue: there are no more free MODEL numbers.` : ''), 'Write');
  if (!ok) return;
  let n = 0;
  const outs = []; for (const it of go) outs.push(await outRecord(it.record));
  showLevel(go.map(it => it.record));
  await exclusive(go.length === 1 ? `Writing MODEL ${pad2(slots[0])}` : `Writing ${go.length} models`, async () => {
    for (const [k, it] of go.entries()) { await state.store.ampPut(slots[k], outs[k]); Object.assign(it, { status: 'written', model: slots[k] }); n++; renderQueue(); }
  });
  if (n === 1) toast(`"${recordLabel(go[0].record)}" is now MODEL ${pad2(go[0].model)}.`, 'ok');
  else if (n) toast(`${n} models written to the pedal.`, 'ok');
  renderQueue();
}
async function removeQueued(it) {
  if (it.status === 'done' && !it.saved && !(await ask(`Remove ${it.name}?`, 'This converted model is not written to the pedal or downloaded yet, so its conversion is lost.', 'Remove', { danger: true }))) return;
  const k = queue.indexOf(it); if (k < 0) return;
  queue.splice(k, 1);
  if (it.status === 'converting') { state.stopConversion?.(); toast('Conversion cancelled.'); }
  renderQueue(); pumpQueue();
}
/** Batch-load cabinet IRs: convert each .wav, then write them together to the next free CAB numbers
 *  (never replacing an occupied one; the ones that do not fit come back as converted .wav downloads). */
async function writeCabBatch(wavs) {
  const ready = [], failed = [];
  for (const f of wavs) {
    try {
      const bytes = new Uint8Array(await f.arrayBuffer());
      const name = f.name.replace(/\.wav$/i, '').slice(0, 15).toUpperCase() || 'CAB';
      const cab = convertIr(bytes, name);
      ready.push({ file: f.name, name: recordLabel(cab.record), record: cab.record, cab, bytes });
    } catch (e) { failed.push(f.name); }
  }
  if (failed.length) toast(`${failed.length} cabinet file${failed.length > 1 ? 's' : ''} could not be used (${failed.join(', ')}).`, 'bad');
  if (!ready.length) return;
  if (!hardware()) {   // offline: keep the first one in the cabinet form, the rest are ready to drop again
    const first = ready[0];
    slotPicked.cab = null; fillSlots();
    cabSource = first.bytes; state.cab = first.cab; $('cab-name').value = first.name;
    $('cab-dropname').textContent = first.file; $('cab-info').hidden = false;
    $('cab-info').textContent = `${first.cab.info.sourceRate} Hz → 44.1 kHz, 512 taps. Ready to write.`;
    toast(`${ready.length} cabinet${ready.length > 1 ? 's' : ''} ready: connect the pedal to write ${ready.length > 1 ? 'them' : 'it'} to ${ready.length > 1 ? 'free CAB numbers' : 'a free CAB number'} (the first is loaded above).`);
    updateButtons(); return;
  }
  if (!await live.live?.hasCabControl()) {
    notice('Update the pedal to the IR-control firmware (31z5 or later) before writing level-calibrated cabinets.');
    for (const r of ready) save(irWav(r.record), `${slug(r.name, 'cab')}.wav`);
    return;
  }
  const total = state.store.irSlots ?? 63;
  const free = [...Array(total).keys()].filter(i => !state.cabs[i]);
  const go = ready.slice(0, free.length), slots = free.slice(0, go.length), rest = ready.slice(go.length);
  const ok = await ask(go.length === 1 ? `Write CAB ${pad2(slots[0] + 1)}?`
    : `Write ${go.length} cabinets?`,
    (go.length === 1 ? `"${go[0].name}" is written to the pedal as CAB ${pad2(slots[0] + 1)}.`
      : `They are written to the free CAB numbers ${slots.map(i => pad2(i + 1)).join(', ')}.`) +
    (rest.length ? ` ${rest.length} more come back as converted .wav downloads: there are no more free CAB numbers.` : ''), 'Write');
  if (!ok) return;
  let n = 0;
  await exclusive(go.length === 1 ? `Writing CAB ${pad2(slots[0] + 1)}` : `Writing ${go.length} cabinets`, async () => {
    for (const [k, r] of go.entries()) { await state.store.irPut(slots[k], r.record); n++; uploaded('cabs', slots[k] + 1, r.name); }
  });
  for (const r of rest) save(irWav(r.record), `${slug(r.name, 'cab')}.wav`);
  if (n === 1) toast(`"${go[0].name}" is now CAB ${pad2(slots[0] + 1)}.`, 'ok');
  else if (n) toast(`${n} cabinets written to the pedal.`, 'ok');
  if (rest.length) toast(`${rest.length} more downloaded as .wav: no free CAB numbers left.`);
  updateButtons();
}
$('amp-queue-write').onclick = () => writeQueued(queue.filter(q => q.status === 'done'));
$('amp-queue-start').onclick = () => { queueRun = true; pumpQueue(); };
$('amp-queue-download').onclick = async () => {
  const items = queue.filter(q => q.record);
  for (const [k, it] of items.entries()) {
    if (k) await new Promise(r => setTimeout(r, 250));   // browsers drop downloads started in the same instant
    await downloadQueued(it);
  }
  if (items.length > 1) { showLevel(items.map(it => it.record)); toast(`${items.length} models downloaded as .fcm files.`, 'ok'); }
};
$('amp-queue-clear').onclick = async () => {
  const pending = queue.some(q => q.status === 'waiting' || q.status === 'converting' || (q.status === 'done' && !q.saved));
  if (pending && !(await ask('Clear the conversion queue?', 'Waiting and running conversions stop, and converted models not yet written or downloaded are lost.', 'Clear', { danger: true }))) return;
  const running = queueBusy(); queue.length = 0; queueRun = false;
  if (running) state.stopConversion?.();
  renderQueue();
};
// Leaving the page loses running conversions and converted models not yet written or downloaded.
addEventListener('beforeunload', e => { if (state.dirty || state.worker || queue.some(q => q.status === 'waiting' || (q.status === 'done' && !q.saved)) || nativeLibrary.waiting) e.preventDefault(); });
// Training audio: the user's own copy of NAM's official input.wav (not redistributable, so not bundled).
function renderTrain() {
  const t = state.train, s = $('train-state');
  s.textContent = t ? `${t.name} · ${Math.round(t.x.length / t.rate)} s at ${t.rate / 1000} kHz` : 'Not chosen · built-in test audio is used';
  s.className = 'trainstate' + (t ? ' ok' : ''); $('train-clear').hidden = !t;
  $('train-pick').firstChild.textContent = t ? 'Change' : 'Choose input.wav';
}
$('train-file').onchange = async e => {
  const f = e.target.files[0]; e.target.value = ''; if (!f) return;
  try {
    const { rate, x } = readWav(new Uint8Array(await f.arrayBuffer()), 600, 'Training audio');
    if (x.length < rate * 20) throw new Error('Training audio should be at least 20 seconds long.');
    state.train = { name: f.name, rate, x: Float32Array.from(x) };
    if (!/input.*\.wav$/i.test(f.name)) toast('Using your own training audio. The official NAM input.wav is recommended.');
    else toast('Training audio set: conversions now use input.wav.', 'ok');
  } catch (err) { toast(`${f.name}: ${err.message}`, 'bad'); }
  renderTrain();
};
$('train-clear').onclick = () => { state.train = null; renderTrain(); };
// Baked cabinet: a cabinet IR folded into every conversion started while it is chosen (the same
// 512 taps a CAB block would play), so the model needs no CAB block after it.
function renderBake() {
  const b = state.bakeCab, s = $('bake-state');
  s.textContent = b ? `${b.name} · baked into each conversion` : 'Not chosen · the model is converted as captured';
  s.className = 'trainstate' + (b ? ' ok' : ''); $('bake-clear').hidden = !b;
  $('bake-pick').firstChild.textContent = b ? 'Change' : 'Choose cabinet .wav';
}
$('bake-file').onchange = async e => {
  const f = e.target.files[0]; e.target.value = ''; if (!f) return;
  try {
    const { h } = convertIr(new Uint8Array(await f.arrayBuffer()), 'CAB');
    state.bakeCab = { name: f.name, h: Float32Array.from(h) };
    toast('Cabinet set: conversions now bake it into the model.', 'ok');
  } catch (err) { toast(`${f.name}: ${err.message}`, 'bad'); }
  renderBake();
};
$('bake-clear').onclick = () => { state.bakeCab = null; renderBake(); };
$('amp-cancel').onclick = () => { if (state.worker && !queueBusy()) { state.stopConversion(); toast('Conversion cancelled.'); } };
$('amp-download').onclick = async () => {
  if (!state.record) return; const label = recordLabel(state.record);
  save(await outRecord(state.record), `${slug(label, 'amp')}.fcm`); showLevel([state.record]); toast(`"${label}" saved as an .fcm file.`, 'ok');
};
$('amp-write').onclick = async () => {
  const i = Number($('amp-slot').value), old = state.models[i], label = recordLabel(state.record);
  if (!(await ask(`Write MODEL ${pad2(i)}?`, `"${label}" is written to the pedal as MODEL ${pad2(i)}${old ? `, replacing "${old.label}"` : ''}.`, old ? 'Replace' : 'Write', { danger: !!old }))) return;
  // Written: forget the number before the lists are read again, so the next model is offered a free one.
  const raw = state.record, out = await outRecord(raw);
  const ok = await exclusive(`Writing MODEL ${pad2(i)}`, async () => { await state.store.ampPut(i, out); slotPicked.amp = null; });
  if (ok) { state.record = null; state.nam = null; state.converted = false; $('amp-info').textContent = `Written as MODEL ${pad2(i)}.`; showLevel([raw]); $('amp-quality').hidden = true; $('amp-progress').hidden = true; $('amp-dropname').textContent = 'Drop .nam or .fcm files'; toast(`"${label}" is now MODEL ${pad2(i)}.`, 'ok'); uploaded('amps', i, label); }
  updateButtons();
};

// ---------- cabinets ----------
function renderCabs() {
  live.refreshCabNames();   // the cabinets' IR selectors on the board list the cabinets just read
  const all = Object.keys(state.cabs), idx = matchingSlots(state.cabs, $('cab-search').value, 1);
  list($('cab-list'), idx.map(i => ({ tag: pad2(i + 1), name: state.cabs[i].label, own: true, sub: `CAB ${pad2(i + 1)}`, buttons: [
    ['Rename', 'ghost', () => renameStored('ir', i), `Rename CAB ${pad2(i + 1)}`],
    ['Download', 'ghost', () => downloadStored(`CAB ${pad2(i + 1)}`, () => state.store.irGet(i), irWav, l => `cab-${pad2(i + 1)}-${slug(l, 'cab')}.wav`), `Download CAB ${pad2(i + 1)} as a .wav file`],
    ['Remove', 'danger', async () => {
    if (await ask(`Remove CAB ${pad2(i + 1)}?`, `"${state.cabs[i].label}" is deleted from the pedal. IR blocks set to it play the built-in cabinet until it is filled again.`, 'Remove', { danger: true }))
      if (await exclusive(`Removing CAB ${pad2(i + 1)}`, () => state.store.irRemove(i))) toast(`CAB ${pad2(i + 1)} removed.`, 'ok');
  }, `Remove CAB ${pad2(i + 1)}`]] })), hardware() ? (all.length ? 'No matching cabinets.' : 'No cabinets yet. Choose Add cabinet to import one.') : offlineText());
  $('cabs-summary').textContent = hardware() ? `${all.length} of ${state.store.irSlots ?? 63} used · CAB 00 is the built-in cabinet` : state.mode === 'demo' ? 'Not in the demo' : 'Not connected';
}
let cabSource = null;
function processCab() {
  $('cab-level').hidden = true;
  try { state.cab = convertIr(cabSource, $('cab-name').value || 'CAB'); const i = state.cab.info; $('cab-info').textContent = `${i.sourceRate} Hz → 44.1 kHz, 512 taps. Ready to write.`; cabLevel(state.cab); }
  catch (e) { state.cab = null; $('cab-info').textContent = e.message; }
  $('cab-info').hidden = false; updateButtons();
}
/** Auto-level for a cabinet: the pedal calibrates every IR to the same peak, so what differs is how loud it sounds.
 *  The CAB block VOL that brings it to the common level is shown with the cabinet (nothing is changed in the file). */
async function cabLevel(cab) {
  const out = $('cab-level'); out.hidden = true;
  if (!$('cab-autolevel').checked || !cab) return;
  const { irLoudness, suggestVol } = await import('./level_match.js?v=1.18.19');
  if (state.cab !== cab) return;
  const s = suggestVol(irLoudness(cab.h)), db = `${s.offsetDb >= 0 ? '+' : ''}${s.offsetDb.toFixed(1)}`;
  out.textContent = s.clamped ? `Auto-level: this cabinet plays ${db} dB from the common level, more than the CAB block VOL can make up. Set VOL to ${s.vol} to come closest.`
    : `Auto-level: this cabinet plays ${db} dB from the common level. Set the CAB block VOL to ${s.vol} to match (80 is the default).`;
  out.hidden = false;
}
async function takeCabFile(f) {
  slotPicked.cab = null; fillSlots();   // a new file: offer the first free CAB again
  $('cab-dropname').textContent = f.name;
  cabSource = new Uint8Array(await f.arrayBuffer()); $('cab-name').value = f.name.replace(/\.wav$/i, '').slice(0, 15).toUpperCase(); processCab();
  if (!state.cab) toast('That file is not a usable impulse response.', 'bad');
}
dropZone($('cab-drop'), $('cab-file'), takeLibraryFiles);
$('cab-name').onchange = () => { if (cabSource) processCab(); };
$('cab-autolevel').onchange = () => { if (cabSource) processCab(); };
$('cab-write').onclick = async () => {
  if(!await live.live?.hasCabControl()){notice('Update the pedal to the IR-control firmware (31z5 or later) before writing level-calibrated cabinets.');return;}
  const i = Number($('cab-slot').value), old = state.cabs[i], label = recordLabel(state.cab.record);
  if (!(await ask(`Write CAB ${pad2(i + 1)}?`, `"${label}" is written to the pedal as CAB ${pad2(i + 1)}${old ? `, replacing "${old.label}"` : ''}.`, old ? 'Replace' : 'Write', { danger: !!old }))) return;
  // Written: forget the number before the lists are read again, so the next cabinet is offered a free one.
  const ok = await exclusive(`Writing CAB ${pad2(i + 1)}`, async () => { await state.store.irPut(i, state.cab.record); slotPicked.cab = null; });
  if (ok) { state.cab = null; cabSource = null; $('cab-info').textContent = `Written as CAB ${pad2(i + 1)}.`; $('cab-dropname').textContent = 'Drop a .wav impulse response'; toast(`"${label}" is now CAB ${pad2(i + 1)}.`, 'ok'); uploaded('cabs', i + 1, label); }
  updateButtons();
};

// ---------- blend two IRs ----------
// Two cabinet IRs mixed offline into one (equal energy, equal-power mix, polarity, alignment delay, low and high cut),
// then handed to the cabinet import above as a 32-bit float WAV, so it is converted and written like any other file.
const blendIr = { a: null, b: null };
let blendTimer = 0, blendName = '';
const blendModule = () => import('./ir_blend.js?v=1.18.19');
const blendNum = (id, lo, hi) => { const v = Number($(id).value); return Number.isFinite(v) ? Math.min(hi, Math.max(lo, v)) : 0; };
function blendOptions() {
  return { mix: blendNum('blend-mix', 0, 100), invertB: $('blend-invert').checked, delayMs: blendNum('blend-delay', -20, 20),
    highpassHz: blendNum('blend-hp', 0, 1000), lowpassHz: blendNum('blend-lp', 0, 20000) };
}
async function takeBlendFile(side, f) {
  const { prepareIr } = await blendModule();
  try { const ir = prepareIr(new Uint8Array(await f.arrayBuffer())); blendIr[side] = { name: f.name, h: ir.h }; $(`blend-${side}-name`).textContent = `${f.name} · ${ir.sourceRate} Hz`; }
  catch (e) { blendIr[side] = null; $(`blend-${side}-name`).textContent = `${f.name}: ${e.message || 'not a usable impulse response'}`; }
  makeBlend();
}
async function makeBlend() {
  const o = blendOptions();
  $('blend-mix-out').textContent = `${100 - o.mix}% A · ${o.mix}% B`;
  if (!blendIr.a || !blendIr.b) { $('blend-state').textContent = 'Choose two .wav IRs to blend.'; return; }
  const { blendIrs, floatWav } = await blendModule();
  try {
    cabSource = floatWav(blendIrs(blendIr.a.h, blendIr.b.h, o));
    const auto = [blendIr.a, blendIr.b].map(x => x.name.replace(/\.wav$/i, '').slice(0, 7)).join('+').slice(0, 15).toUpperCase();
    if (!$('cab-name').value || $('cab-name').value === blendName) $('cab-name').value = blendName = auto;
    $('cab-dropname').textContent = `Blend of ${blendIr.a.name} and ${blendIr.b.name}`;
    processCab();
    $('blend-state').textContent = state.cab ? 'The blend is the cabinet above, ready to write.' : '';
  } catch (e) { $('blend-state').textContent = e.message || 'These IRs cannot be blended.'; }
}
function blendSoon() { clearTimeout(blendTimer); blendTimer = setTimeout(makeBlend, 120); }
$('blend-a-file').onchange = e => { const f = e.target.files[0]; e.target.value = ''; if (f) takeBlendFile('a', f); };
$('blend-b-file').onchange = e => { const f = e.target.files[0]; e.target.value = ''; if (f) takeBlendFile('b', f); };
for (const id of ['blend-mix', 'blend-delay', 'blend-hp', 'blend-lp']) $(id).oninput = blendSoon;
$('blend-invert').onchange = blendSoon;
const nudge = n => { $('blend-delay').value = (blendNum('blend-delay', -20, 20) + n * 1000 / 44100).toFixed(3); makeBlend(); };
$('blend-minus').onclick = () => nudge(-1);
$('blend-plus').onclick = () => nudge(1);
$('blend-align').onclick = async () => {
  if (!blendIr.a || !blendIr.b) { toast('Choose both IRs first.', 'bad'); return; }
  const { bestLag, RATE } = await blendModule(), m = bestLag(blendIr.a.h, blendIr.b.h);
  // A later B is lined up by delaying A, which the delay control does with a negative value.
  $('blend-delay').value = (-m.lag * 1000 / RATE).toFixed(3); $('blend-invert').checked = m.inverted;
  await makeBlend();
  toast(!m.lag && !m.inverted ? 'The two IRs are already aligned.' : m.inverted ? `Aligned by ${Math.abs(m.lag)} samples, with B's polarity inverted.` : `Aligned by ${Math.abs(m.lag)} samples.`, 'ok');
};

// ---------- TONE3000 ----------
// Pick a capture or an IR on tone3000.com and load it here (web/tone3000.js). Without a registered TONE3000 app the
// button opens tone3000.com in a new tab: download the file there and drop it on this page.
async function tone3000Pick(kind) {
  const T = await import('./tone3000.js?v=1.18.19'), note = $(`${libraryPrefix(kind)}-tone3000-note`);
  if (!T.CLIENT_ID) {
    window.open(T.SITE, '_blank', 'noopener');
    note.textContent = kind === 'cabs' ? 'TONE3000 opened in a new tab. Download an IR (.wav) there, then drop it here.'
      : 'TONE3000 opened in a new tab. Download a NAM A2 capture (.nam, "lite" converts fastest) there, then drop it here.';
    return;
  }
  const redirectUri = new URL('tone3000_callback.html', location.href).href.replace(/[?#].*$/, '');
  const { verifier, challenge } = await T.pkcePair(), st = T.base64url(crypto.getRandomValues(new Uint8Array(16)));
  const pop = window.open(T.authorizeUrl({ clientId: T.CLIENT_ID, redirectUri, challenge, state: st, kind }), 'tone3000', 'width=520,height=760');
  if (!pop) { toast('Allow pop-ups for this site to pick on TONE3000.', 'bad'); return; }
  note.textContent = 'Pick a tone in the TONE3000 window.';
  const search = await new Promise(done => {
    const timer = setInterval(() => { if (pop.closed) finish(null); }, 600);
    const on = e => { if (e.origin === location.origin && e.source === pop && typeof e.data?.tone3000 === 'string') finish(e.data.tone3000); };
    function finish(v) { clearInterval(timer); removeEventListener('message', on); done(v); }
    addEventListener('message', on);
  });
  const cb = search == null ? { canceled: true } : T.parseCallback(search);
  if (cb.canceled || !cb.code) { note.textContent = cb.error ? `TONE3000: ${cb.error}` : 'Nothing picked on TONE3000.'; return; }
  if (cb.state !== st) { note.textContent = 'The TONE3000 answer did not match this request, so it was ignored.'; return; }
  try {
    note.textContent = 'Loading from TONE3000…';
    const base = T.apiBase(), token = await T.exchangeCode({ code: cb.code, verifier, redirectUri, base });
    const { tone, models } = await T.toneFiles({ toneId: cb.toneId, token, base }), pick = T.usable(models, kind)[0];
    if (!pick) { note.textContent = kind === 'cabs' ? 'This tone has no IR file.' : 'This tone has no NAM A2 capture, which is what Frost converts.'; return; }
    const f = new File([await T.download({ model: pick, token, relay: T.relayRoot() })], T.fileName(pick, tone, kind));
    note.textContent = `${f.name}, ${T.credit(tone)}.`;
    if (kind === 'cabs' && $('blend-open').open) await takeBlendFile(!blendIr.a ? 'a' : 'b', f);
    else await takeLibraryFiles([f]);
  } catch (e) {
    note.textContent = `${e.message || 'TONE3000 could not be reached.'} You can still download the file on tone3000.com and drop it here.`;
  }
}
$('amp-tone3000').onclick = () => tone3000Pick('amps');
$('cab-tone3000').onclick = () => tone3000Pick('cabs');

// ---------- auto-level for AMP models ----------
// The converted (or dropped) .fcm is kept as is; what is written or downloaded is a copy whose output stage is scaled
// so every model plays at about the same level on the same playing. Computed once per record.
const leveledRecords = new WeakMap();
async function outRecord(r) {
  if (!$('amp-autolevel').checked) return r;
  if (!leveledRecords.has(r)) {
    const { levelMatchFcm } = await import('./level_match.js?v=1.18.19');
    try { leveledRecords.set(r, levelMatchFcm(r)); } catch { leveledRecords.set(r, { record: r, applied: false }); }
  }
  return leveledRecords.get(r).record;
}
/** What auto-level did to the records just written or downloaded, under the AMP import. */
function showLevel(records) {
  const out = $('amp-level'), done = records.map(r => leveledRecords.get(r)).filter(m => m?.applied);
  out.hidden = !$('amp-autolevel').checked || !records.length;
  if (out.hidden) return;
  const db = m => `${m.gainDb >= 0 ? '+' : ''}${m.gainDb.toFixed(1)}`;
  out.textContent = records.length > 1 ? `Auto-level: ${done.length} of ${records.length} models brought to the common level.`
    : done.length ? `Auto-level: ${db(done[0])} dB, so this model plays at the common level.`
    : 'Auto-level: this model is left as it is (already at the common level, or too far from it to change safely).';
}

// ---------- presets ----------
/** Load preset i (0..59) on the pedal; asks first when live edits would be lost. */
async function loadPreset(i) {
  if (state.dirty && !await ask(`Load preset ${pad2(i + 1)}?`, 'Unsaved live edits will be replaced.', 'Load')) return false;
  const ok = await exclusive('Loading preset', async () => {
    dropCompare();   // another preset ends a comparison: the edits it kept are gone
    clearPartial();
    try { await live.live.loadPreset(i); } finally { await live.ackRefusals(); }   // its own error says why; no second popup
    state.dirty = false; state.fresh = false; renderDirty();
    const c = await live.live.chain(); if (c) await live.renderOwned(c);
  }, refreshCurrent);
  if (ok) toast(state.presets[i] ? `Preset ${pad2(i + 1)} loaded.` : `Slot ${pad2(i + 1)} is empty: build a sound here and save it.`, 'ok');
  return ok;
}
/** The preset the pedal is really on right now (null when it does not answer). */
async function pedalCurrent() { try { return (await live.live?.presetStatus())?.current ?? null; } catch { return null; } }
/** The pedal moved to another preset (footswitch) while the page still showed the old one: nothing here belongs to it any more. */
function pedalSwitched(now) {
  const lost = state.dirty ? takeDraft() : null;
  if (live.live) { live.live.cabSeen = {}; live.live.ctlSeen = undefined; }   // what was seen belonged to the old preset
  dropCompare(); state.dirty = false; state.fresh = false; clearPartial(); live.clearHistory?.(); renderDirty(); updateButtons();
  toast(`The pedal switched to ${now != null ? 'preset ' + pad2(now + 1) : 'another preset'}. Your edits to the previous preset are no longer shown here, and nothing was written.`, 'bad');
  if (lost) offerDraft(lost);
}
// ---------- unsaved edits: kept so they can be put back ----------
// While a preset has unsaved edits, the chain as edited (what the Editor shows: order, effects, switches, knob values)
// is kept in memory and in this browser. If the pedal switches away (from its own footswitch or another page), or the
// tab is closed, the edits can be put back on that preset with one press; nothing is written until it is saved.
function snapshotDraft() {
  const c = live.chainState; if (!c || state.current == null) return null;
  const slots = c.types.map((type, s) => { const v = live.vals?.[s]; return { type, enabled: v?.enabled ?? !!c.enabled?.[s], values: v && v.type === type ? [...v.values] : [], cab: hasCab(type) ? live.live?.cabSeen?.[s] ?? null : null }; });
  return { index: state.current, native: isNative(), at: Date.now(), order: [...c.order], slots, ctl: live.live?.ctlSeen ?? null };
}
function keepDraft() {
  clearTimeout(draftTimer);
  draftTimer = setTimeout(() => {
    if (!state.dirty) return;
    draft = snapshotDraft(); if (draft) offered = null;   // new edits replace an older offer
    try { if (draft) localStorage.setItem(DRAFT_KEY, JSON.stringify(draft)); } catch {}
  }, 400);
}
/** The edits as last kept, and forgotten here (the chain shown may already be the new preset's, so it is not read again). */
function takeDraft() { clearTimeout(draftTimer); const d = draft; draft = null; return d; }
function forgetDraft() { clearTimeout(draftTimer); draft = null; try { localStorage.removeItem(DRAFT_KEY); } catch {} }
function offerDraft(d) {
  offered = d; const b = $('draft-banner'); if (!b) return;
  b.hidden = false;
  $('draft-text').textContent = `Your edits to preset ${pad2(d.index + 1)} were not saved. Restore them to keep working, then save.`;
}
function hideDraft() { offered = null; $('draft-banner').hidden = true; }
$('draft-drop').onclick = () => { hideDraft(); forgetDraft(); };
$('draft-restore').onclick = async () => {
  const d = offered; if (!d || !live.attached || state.op || isBusy()) { if (!live.attached) toast('Connect the pedal to restore the edits.', 'bad'); return; }
  if (!(await ask(`Restore your edits to preset ${pad2(d.index + 1)}?`, `The pedal goes to preset ${pad2(d.index + 1)} and your edits are put back on it. Nothing is saved until you press Save.`, 'Restore'))) return;
  let failed = 0;
  const ok = await exclusive('Restoring your edits', async () => {
    try { await live.live.loadPreset(d.index); } finally { await live.ackRefusals(); }
    failed = await restoreChain(d);
  });
  if (!ok) return;
  hideDraft(); await refreshCurrent();
  state.dirty = true; renderDirty(); keepDraft();
  toast(failed ? `Edits restored, but the pedal refused ${failed} step${failed > 1 ? 's' : ''}. Check the preset before saving.` : `Your edits to preset ${pad2(d.index + 1)} are back. Save to keep them.`, failed ? 'bad' : 'ok');
};
// Edits left from a closed tab: offered once the pedal is connected.
try { const old = JSON.parse(localStorage.getItem(DRAFT_KEY) || 'null'); if (old && Array.isArray(old.slots) && Number.isInteger(old.index)) offered = old; } catch {}
/** A comparison or restore that did not fully reach the pedal: a persistent warning, and no quick save until a reload or a new edit. */
function setPartial() {
  state.partial = true;
  let b = $('partial-banner');
  if (!b) {
    b = document.createElement('span'); b.id = 'partial-banner'; b.className = 'comparebanner'; b.style.borderColor = 'var(--red, #d9534f)'; b.setAttribute('role', 'alert');
    const ref = $('compare-banner'); ref.parentNode.insertBefore(b, ref);
  }
  b.textContent = 'Your edits could only be partly restored on the pedal. Quick save is off: load the preset again from the list, or make a new edit to continue.';
  b.hidden = false; updateButtons();
}
function clearPartial() { state.partial = false; const b = $('partial-banner'); if (b) b.hidden = true; }
$('undo-edit').onclick = () => live.undo();
$('redo-edit').onclick = () => live.redo();
$('all-bass').onclick = () => live.allInstr();

// ---------- compare with the saved preset (A/B) ----------
// Compare plays the saved version of the current preset and keeps the edited chain in memory; pressing it again
// writes that chain back to the pedal block by block. Nothing is saved either way.
const wait = ms => new Promise(r => setTimeout(r, ms));
function dropCompare() { if (!state.compare) return; state.compare = null; live.locked = false; }
/** The chain the pedal plays now: block order and every block's type, switch, parameters and cabinet. */
async function readChain() {
  const c = await live.live.chain(); if (!c) throw new Error('The pedal did not answer.');
  const slots = [];
  for (let s = 0; s < c.types.length; s++) {
    const d = await live.live.slot(s); if (!d) throw new Error('A block could not be read from the pedal.');
    const cab = hasCab(d.type) ? await live.live.cab(s) : null;
    slots.push({ type: d.type, enabled: d.enabled, values: [...d.values], cab: cab ? cab.number : null });
  }
  return { order: [...c.order], slots, ctl: await live.live.ctl() };
}
/** Put a readChain() snapshot back: per block the effect, then its parameters (and cabinet), then its switch; the order last. Returns how many steps the pedal refused. */
async function restoreChain(snap) {
  let failed = 0;
  for (let s = 0; s < snap.slots.length; s++) {
    const want = snap.slots[s]; let now = await live.live.slot(s);
    if (!now) { failed++; continue; }
    if (now.type !== want.type) { if (!await live.live.setType(s, want.type)) { failed++; continue; } now = await live.live.slot(s); if (!now) { failed++; continue; } }
    if (want.type === 255) continue;
    for (let p = 0; p < want.values.length; p++) if (now.values[p] !== want.values[p] && !await live.live.setParam(s, p, want.values[p])) failed++;
    if (want.cab != null) { const cab = await live.live.cab(s); if (cab && cab.number !== want.cab && !await live.live.setCab(s, want.cab)) failed++; }
    if (now.enabled !== want.enabled && !await live.live.setEnabled(s, want.enabled)) failed++;
  }
  const c = await live.live.chain();
  if (c && c.order.join() !== snap.order.join() && !await live.live.setOrder(snap.order)) failed++;
  if (snap.ctl != null && await live.live.ctl() !== snap.ctl && !await live.live.setCtl(snap.ctl)) failed++;
  return failed;
}
async function toggleCompare() {
  if (state.op || isBusy() || !live.attached) return;
  if (state.compare) { endCompare(true); return; }
  const i = state.current;
  if (!state.dirty || i == null || !state.presets[i]) return;
  for (let k = 0; k < 20 && (live.busy || live.pending.size); k++) await wait(50);   // let the last knob turn reach the pedal first
  const hist = live.hist;
  let switched = false;
  if (await exclusive('Loading the saved version', async () => {
    const now = await pedalCurrent(); if (now !== i) { switched = true; if (now != null) pedalSwitched(now); else toast('Could not confirm which preset the pedal is on. Nothing was changed.', 'bad'); return; }
    const snap = await readChain();
    state.compare = { index: i, snap, hist };
    try { try { await live.live.loadPreset(i); } finally { await live.ackRefusals(); } }
    catch (e) {   // the recall may have half happened: put the edits back before dropping the comparison
      let f = 0; try { f = await restoreChain(snap); if (f) f = await restoreChain(snap); } catch { f = 1; }
      dropCompare(); live.hist = hist; if (f) setPartial();
      throw e;
    }
    live.locked = true;
    const c = await live.live.chain(); if (c) await live.renderOwned(c);
  }, refreshCurrent) && !switched) toast('Playing the saved version. Press Compare to go back to your edits.', 'ok');
}
/** Leave the comparison: restore = true writes the edited chain back to the pedal (dirty stays true). */
async function endCompare(restore) {
  const cmp = state.compare; if (!cmp) return true;
  if (!restore) { dropCompare(); return true; }
  if (state.op || isBusy()) return false;
  let failed = 0, switched = false;
  const ok = await exclusive('Returning to your edits', async () => {
    const now = await pedalCurrent(); if (now !== cmp.index) { switched = true; if (now != null) pedalSwitched(now); else toast('Could not confirm which preset the pedal is on. Your edits are kept: press Compare again.', 'bad'); return; }   // no answer is not a switch: keep the edits
    try { failed = await restoreChain(cmp.snap); if (failed) failed = await restoreChain(cmp.snap); }   // refused steps get a second go
    catch (e) { dropCompare(); live.hist = cmp.hist; setPartial(); throw e; }
    dropCompare();
    live.hist = cmp.hist;   // the undo history the comparison's recall cleared
    if (failed) setPartial();
    const c = await live.live.chain(); if (c) await live.renderOwned(c);
    live.emitHistory();
  }, refreshCurrent);
  if (ok && !switched) toast(failed ? `Back to your edits, but the pedal refused ${failed} step${failed > 1 ? 's' : ''}.` : 'Back to your edits.', failed ? 'bad' : 'ok');
  return ok;
}
$('compare-saved').onclick = toggleCompare;
/** The 48 kHz firmware (and the demo) steps through every place and loads an empty one as an empty chain; regular Frost refuses those. */
const stepsEmpty = () => nativeStore() || state.mode === 'demo';
/** Previous/next place from the current one, wrapping like the pedal's footswitch; stored presets only where the pedal refuses empty ones. */
function presetStep(dir) {
  if (stepsEmpty()) return state.current != null && state.current < PRESETS ? (state.current + dir + PRESETS) % PRESETS : dir > 0 ? 0 : PRESETS - 1;
  const used = Object.keys(state.presets).map(Number).sort((a, b) => a - b);
  if (!used.length) return null;
  const from = state.current != null && state.current < PRESETS ? state.current : dir > 0 ? -1 : PRESETS;
  return dir > 0 ? (used.find(i => i > from) ?? used[0]) : ([...used].reverse().find(i => i < from) ?? used[used.length - 1]);
}
function renderPresetNav() {
  const nav = $('preset-nav'), on = !!state.store && live.attached, cur = state.current, p = cur != null ? state.presets[cur] : null;
  nav.hidden = !on; if (!on) { renderDirty(); studioTitle(); return; }
  const known = cur != null && cur < PRESETS;
  keepName($('preset-nav-name'), !!(known && p?.name));
  if (state.fresh) {   // 00 New preset, until it is saved or another preset is loaded
    $('preset-nav-num').hidden = false; $('preset-nav-num').textContent = '00'; $('preset-nav-name').textContent = 'NEW PRESET';
    $('preset-prev').disabled = $('preset-next').disabled = !(stepsEmpty() || Object.keys(state.presets).length) || !!state.op; $('preset-nav-open').disabled = !!state.op;
    if (!pick.el.hidden) { if (state.op) pickOpen(false); else pickRender(); }
    renderDirty(); studioTitle(); return;
  }
  $('preset-nav-num').hidden = !known; $('preset-nav-num').textContent = known ? pad2(cur + 1) : '';
  $('preset-nav-name').textContent = known ? (p ? p.name || '(no name)' : 'empty') : 'No preset';
  const none = !(stepsEmpty() || Object.keys(state.presets).length) || !!state.op;
  $('preset-prev').disabled = $('preset-next').disabled = none;
  $('preset-nav-open').disabled = !!state.op;
  if (!pick.el.hidden) { if (state.op) pickOpen(false); else pickRender(); }
  renderDirty(); studioTitle();
}
// Preset picker: stored slots load; empty slots open Save as without writing.
const pick = { el: $('preset-pick'), list: $('preset-pick-list'), search: $('preset-pick-search'), active: -1, rows: [] };
function pickRender() {
  const q = pick.search.value.trim().toLowerCase(), all = Array.from({length: PRESETS}, (_, i) => i);
  pick.rows = all.filter(i => !q || (state.presets[i] ? state.presets[i].name || '' : `Empty ${translate('Empty') || ''}`).toLowerCase().includes(q) || pad2(i + 1).includes(q) || String(i + 1) === q);
  if (!q || 'new preset'.includes(q) || '00'.startsWith(q)) pick.rows.unshift(-1);   // first: 00 New preset, an empty chain
  if (!pick.rows.includes(pick.rows[pick.active])) pick.active = Math.max(0, pick.rows.indexOf(state.current));
  pick.list.textContent = '';
  pick.rows.forEach((i, k) => {
    if (i < 0) {   // 00 New preset: every block emptied, to build a sound from nothing (saved like any edit)
      const li = document.createElement('li'); li.role = 'option'; li.id = 'pick-new'; li.className = 'picknew' + (k === pick.active ? ' active' : '');
      const n = document.createElement('span'); n.className = 'picknum'; n.textContent = '00';
      const t = document.createElement('span'); t.className = 'pickname'; t.textContent = 'New preset';
      const m = document.createElement('span'); m.className = 'pickmark'; m.textContent = 'empty';
      li.append(n, t, m); li.onclick = () => pickChoose(-1); pick.list.appendChild(li); return;
    }
    const li = document.createElement('li'); li.role = 'option'; li.id = `pick-${i}`; li.dataset.i = i;
    const preset = state.presets[i];
    li.className = (i === state.current ? 'current' : '') + (k === pick.active ? ' active' : '') + (!preset ? ' vacant' : '');
    li.setAttribute('aria-selected', i === state.current);
    const n = document.createElement('span'); n.className = 'picknum'; n.textContent = pad2(i + 1);
    const t = document.createElement('span'); t.className = 'pickname'; keepName(t, !!preset?.name); t.textContent = preset ? preset.name || '(no name)' : 'Empty';
    li.append(n, t);
    if (i === state.current) { const m = document.createElement('span'); m.className = 'pickmark'; m.textContent = 'playing'; li.append(m); }
    else if (!preset) { const m = document.createElement('span'); m.className = 'pickmark empty'; m.textContent = 'Save here'; li.append(m); }
    if (!preset && $('save-as-toggle').disabled) li.setAttribute('aria-disabled', 'true');
    li.onclick = () => pickChoose(i);
    pick.list.appendChild(li);
  });
  if (!pick.rows.some(i => i >= 0)) { const li = document.createElement('li'); li.className = 'pickempty'; li.textContent = all.length ? 'No preset matches.' : 'No presets saved yet.'; pick.list.appendChild(li); }
  $('preset-pick-count').textContent = `${pick.rows.filter(i => i >= 0).length} of ${all.length} slots${q ? ' match' : ''} · select to load or save`;
  const a = pick.rows[pick.active]; pick.search.setAttribute('aria-activedescendant', a == null ? '' : a < 0 ? 'pick-new' : `pick-${a}`);
  pick.list.querySelector('.active')?.scrollIntoView({ block: 'nearest' });
}
function pickOpen(on) {
  if (on && (state.op || !state.store)) return;
  pick.el.hidden = !on; $('preset-nav-open').setAttribute('aria-expanded', on);
  if (on) { pick.search.value = ''; pick.active = -1; pickRender(); pick.search.focus(); }
}
function pickChoose(i) {
  if (i < 0) { pickOpen(false); $('preset-nav-open').focus(); newPreset(); return; }   // 00 New preset
  if (!state.presets[i]) {
    if ($('save-as-toggle').disabled) return;
    pickOpen(false); saveAsOpen(true);
    $('save-slot').value = String(i); delete $('save-name').dataset.edited; fillPresetSlots();
    $('save-name').focus(); $('save-name').select(); return;
  }
  pickOpen(false); $('preset-nav-open').focus(); if (i !== state.current) loadPreset(i);
}
const freeSlot = () => [...Array(PRESETS).keys()].find(k => !state.presets[k]);
/** The empty preset New preset loads: the last slot holding a preset named EMPTY with no block in it (the website wrote it). */
function emptyTemplate() {
  const raw = state.presets?.records;
  for (let k = PRESETS - 1; k >= 0; k--) {
    if (state.presets[k]?.name !== 'EMPTY') continue;
    if (!raw?.[k]) return k;   // the demo keeps no records here: the name is enough
    try { if (readPresetRecord(raw[k]).types.every(t => t === 255)) return k; } catch { /* not a preset */ }
  }
  return undefined;
}
/** 00 New preset: load the empty preset (written once to the last free slot, named EMPTY, when there is none yet), so
 *  the whole chain empties in one recall. Save then puts the new sound in the first free slot, never over EMPTY. */
async function newPreset() {
  if (state.dirty && !await ask('Start a new preset?', 'The chain is emptied. Unsaved live edits will be lost.', 'Start new')) return false;
  let at = emptyTemplate();
  if (at === undefined) {
    const free = [...Array(PRESETS).keys()].reverse().find(k => !state.presets[k]);
    if (free === undefined) { notice('Every preset slot is taken, so there is no room for the empty preset. Delete a preset on the Presets page and try again.'); return false; }
    const n = state.store.slots || 6;
    const rec = buildPresetRecord('EMPTY', { types: Array(n).fill(255), enabled: Array(n).fill(0), values: Array.from({ length: n }, () => []), order: [...Array(n).keys()], cabs: Array(n).fill(0) });
    if (!await exclusive('Writing the empty preset', () => state.store.presetPut(free, rec), refreshPresets)) return false;
    at = free;
  }
  const ok = await exclusive('New preset', async () => {
    dropCompare(); clearPartial();
    try { await live.live.loadPreset(at); } finally { await live.ackRefusals(); }
    live.clearHistory?.(); state.dirty = false; state.fresh = true; renderDirty();
    const c = await live.live.chain(); if (c) await live.renderOwned(c);
  }, refreshCurrent);
  if (ok) { state.fresh = true; renderPresetNav(); updateButtons(); const f = freeSlot(); toast(f === undefined ? 'New preset: the chain is empty. Every slot is taken: use Save as to choose which one to replace.' : `New preset: the chain is empty. Save puts it in slot ${pad2(f + 1)}, the first free one.`, 'ok'); }
  return ok;
}
$('preset-nav-open').onclick = () => pickOpen(pick.el.hidden);
pick.search.oninput = () => { pick.active = 0; pickRender(); };
pick.search.onkeydown = e => {
  if (e.key === 'ArrowDown' || e.key === 'ArrowUp') { e.preventDefault(); if (pick.rows.length) { pick.active = (pick.active + (e.key === 'ArrowDown' ? 1 : -1) + pick.rows.length) % pick.rows.length; pickRender(); } }
  else if (e.key === 'Enter') { e.preventDefault(); const i = pick.rows[pick.active]; if (i != null) pickChoose(i); }
  else if (e.key === 'Escape') { e.preventDefault(); pickOpen(false); $('preset-nav-open').focus(); }
};
document.addEventListener('pointerdown', e => { if (!pick.el.hidden && !$('preset-nav').contains(e.target)) pickOpen(false); });
$('preset-prev').onclick = () => { const i = presetStep(-1); if (i != null) loadPreset(i); };
$('preset-next').onclick = () => { const i = presetStep(1); if (i != null) loadPreset(i); };
/* ---------- Presets: the Library (table of all slots, detail of the selected one) ---------- */
const usage = new UsageView($('usage'), $('usage-open'), document.querySelector('#view-presets .lib'));   // Presets: Effect usage
const lib = { sel: null, anchor: null, checked: new Set(), filter: 'all', recs: new Map(), seen: null, token: 0, catalog: null, reading: null, pending: null };
// A new order being made by dragging the rows (lib.pending[position] = the slot whose preset goes there): the list shows it
// at once, the pedal gets it only on "Send to pedal" (sendOrder), "Discard" drops it.
const srcAt = k => (lib.pending ? lib.pending[k] : k);
loadCatalog().then(c => { lib.catalog = c; renderPresets(); }).catch(() => {});
const CAT_CODE = ['DRV', 'DST', 'DLY', 'RVB', 'MOD', 'DYN', 'UTL', 'AMP', 'PIT'];
const SVG = {
  pencil: '<svg viewBox="0 0 20 20" width="16" height="16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3.5 16.5l.8-3.6L13.6 3.6a1.6 1.6 0 012.3 0l.5.5a1.6 1.6 0 010 2.3L7.1 15.7z"/><path d="M12 5.2l2.8 2.8"/></svg>',
  trash: '<svg viewBox="0 0 20 20" width="17" height="17" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M4 6h12M8 6V4h4v2M5.5 6l.8 10h7.4l.8-10M8.5 9v4.5M11.5 9v4.5"/></svg>',
};
const hx = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
/** The chain of preset i as the table and the detail show it, or null when its record is not read yet. */
function libChain(i) {
  const d = lib.recs.get(i), cat = lib.catalog; if (!d || !cat) return null;
  const blocks = d.order.map(slot => {
    const type = d.types[slot], eff = type === 255 ? null : cat.effects[type] || null, on = !!d.enabled[slot];
    const p = eff?.params?.[0], v = d.values[slot]?.[0];
    return { type, eff, on, color: eff ? chainColor(cat, eff.category) : null, param: p && v != null ? `${niceName(p.name)} ${formatValue(p, v)}` : '', code: !eff ? '' : type === 3 ? 'CAB' : type === 33 ? 'NAM' : CAT_CODE[eff.category] || '', v };
  });
  const amp = blocks.find(b => b.eff && gearKind(b.type, b.eff) === 'amp'), nam = blocks.find(b => b.type === 33);
  let ampName = amp ? niceName(amp.eff.name) : '';
  if (!ampName && nam) { const n = Math.round(nam.v || 0), m = n >= 1 ? state.models[n] : null; ampName = m?.label || 'NAM capture'; }
  return { blocks, amp: ampName };
}
/** A pedal record keeps DSP-unit floats (cabinet VOL 100 is 2.0): show the knob values the pedal screen shows. The demo's are human already. */
function libHuman(d, stored) {
  if (!stored) return d;
  d.values = d.values.map((v, k) => {
    if (d.types[k] === 255) return v;
    if (isOld(lib.catalog)) return d.types[k] === 0 ? v.slice(0, 1).map(x => Math.round(Math.max(0, Math.min(4, x)) * 25)) : storedValuesToHuman(d.types[k], v);
    const b = playedBlock(d.types[k], v); d.types[k] = b.type;
    const h = storedValuesToHuman(b.type, b.values); if (!isNative()) return h;
    // the 48 kHz firmware plays a regular preset's NAM block without a capture, switched off, and has shorter delays
    if (b.type === 33 && !d.native) { d.enabled[k] = 0; h[0] = 0; }
    return h.map((x, i) => Math.min(x, lib.catalog.effects[b.type]?.params[i]?.max ?? x));
  });
  return d;
}
/** Read preset i's record (cached). The demo is in memory; on a pedal only the selected row is read, one presetGet. */
async function libRead(i) {
  if (lib.recs.has(i) || !state.store || !state.presets[i]) return;
  if (state.mode !== 'demo' && (state.op || isBusy())) return;
  const read = async () => { try { lib.recs.set(i, libHuman(readPresetRecord(await state.store.presetGet(i), { floats: state.mode !== 'demo' }), state.mode !== 'demo')); } catch { lib.recs.set(i, null); } };
  if (state.mode === 'demo') { await read(); return; }
  const p = lib.reading = exclusive('Reading a preset', read, async () => {});   // a load waits for it (libLoad) instead of being refused
  try { await p; } finally { if (lib.reading === p) lib.reading = null; }
}
/** Load preset i from the Library: after the selected row's read, which holds the pedal for a moment. */
async function libLoad(i) { await lib.reading; return loadPreset(i); }
// a new list of presets (connecting, or read again after any change: save, rename, move, delete, import) brings every
// record with it (store.js presets): every row's chain is ready at once, and stays until the list is read again
function libSeen() {
  if (lib.seen === state.presets) return;
  lib.seen = state.presets; lib.recs.clear(); lib.pending = null;   // a list read again: an order not sent is dropped
  const raw = state.presets?.records, stored = state.mode !== 'demo';
  if (raw) for (const [k, r] of Object.entries(raw)) if (state.presets[k]) { try { lib.recs.set(+k, libHuman(readPresetRecord(r, { floats: stored }), stored)); } catch { /* read it when chosen */ } }
}
function libSwapCache(a, b) { const x = lib.recs.get(a), y = lib.recs.get(b); lib.recs.delete(a); lib.recs.delete(b); if (y) lib.recs.set(a, y); if (x) lib.recs.set(b, x); }
const libShown = () => {
  const q = ($('preset-search').value || '').trim().toLowerCase(), out = [];
  for (let k = 0; k < PRESETS; k++) {
    const i = srcAt(k), p = state.presets[i];
    if (lib.filter === 'used' && !p || lib.filter === 'empty' && p) continue;
    if (q) { const amp = (libChain(i)?.amp || '').toLowerCase(); if (!p || !((p.name || '').toLowerCase().includes(q) || amp.includes(q) || pad2(k + 1).includes(q) || String(k + 1) === q)) continue; }
    out.push(i);
  }
  return out;
};
function libChainEl(i) {
  const c = libChain(i), box = hx('span', 'libchain'); box.setAttribute('aria-hidden', 'true');
  for (let k = 0; k < (c?.blocks.length || state.store?.slots || 6); k++) {
    const b = c?.blocks[k], q = hx('i', 'sq' + (!state.presets[i] ? ' empty' : !b ? ' unknown' : !b.eff ? ' empty' : b.on ? '' : ' off'));
    if (b?.eff) { q.style.setProperty('--sq', b.color); q.title = `${niceName(b.eff.name)}${b.on ? '' : ' (bypassed)'}`; }
    box.append(q);
  }
  return box;
}
function libRow(i) {
  const at = lib.pending ? lib.pending.indexOf(i) : i;   // where the preset is in the new order (its slot, when there is none)
  const p = state.presets[i], tr = hx('tr', 'librow' + (p ? '' : ' isempty') + (at !== i && p ? ' moved' : '')); tr.dataset.i = i; tr.dataset.at = at; tr.tabIndex = 0;
  tr.setAttribute('aria-label', `Preset ${pad2(at + 1)} ${p ? p.name : 'empty'}${at !== i && p ? `, moved from ${pad2(i + 1)}` : ''}`);
  if (libCanDrag()) { tr.draggable = true; tr.title = p ? 'Drag to change the order (Alt+↑ / Alt+↓)' : ''; }
  const ck = hx('td', 'c-check'), lab = hx('label', 'libcheck'), inp = hx('input'); inp.type = 'checkbox'; inp.setAttribute('aria-label', `Select preset ${pad2(i + 1)}`); inp.tabIndex = -1;
  lab.append(inp, hx('i')); ck.append(lab);
  const nm = keepName(hx('td', 'c-name', p ? p.name || '(no name)' : 'Empty'), !!p?.name);
  const amp = hx('td', 'c-amp'), a = libChain(i)?.amp;
  if (a) amp.append(hx('i', 'ampdot'), hx('span', 'ampname', a));
  if (i === state.current && p) amp.append(hx('span', 'libactive', 'Active'));
  const ch = hx('td', 'c-chain'); ch.append(libChainEl(i));
  const slot = hx('td', 'c-slot', pad2(at + 1));
  if (at !== i && p) slot.append(hx('small', 'libfrom', `was ${pad2(i + 1)}`));
  tr.append(ck, slot, nm, ch, amp);
  return tr;
}
function libPaintSel() {
  for (const tr of $('preset-list').children) {
    const i = Number(tr.dataset.i), on = lib.checked.has(i);
    tr.classList.toggle('sel', i === lib.sel); tr.classList.toggle('checked', on);
    const c = tr.querySelector('input'); if (c) c.checked = on;
    tr.setAttribute('aria-selected', i === lib.sel);
  }
  const n = lib.checked.size, shown = libShown();
  $('lib-bar').hidden = !n; $('lib-selcount').textContent = `${n} selected`;
  $('lib-move').hidden = n !== 1;
  $('lib-all').checked = n > 0 && shown.every(i => lib.checked.has(i)); $('lib-all').indeterminate = n > 0 && !$('lib-all').checked;
  for (const id of ['lib-export', 'lib-move', 'lib-clear']) $(id).disabled = !!state.op || !state.store || !!lib.pending;
  libOrderBar();
  $('lib-export').hidden = $('lib-clear').hidden = ![...lib.checked].some(i => state.presets[i]);
}
async function exportPresets(idx) {
  const s = state.store, done = [];
  await exclusive('Downloading a preset', async () => {
    for (const i of idx) {
      const p = await s.presetFile(i);
      save(new TextEncoder().encode(JSON.stringify(p, null, 1)), `frost-preset-${pad2(i + 1)}-${slug(p.name, 'preset')}.frostpreset`); done.push(i);
      if (idx.length > 1) await new Promise(r => setTimeout(r, 250));   // browsers drop downloads started in the same instant
    }
  }, async () => {});
  if (done.length) toast(done.length === 1 ? `Preset ${pad2(done[0] + 1)} exported.` : `${done.length} presets exported.`, 'ok');
}
async function renameAt(i) {
  const n = await ask(`Rename preset ${pad2(i + 1)}`, '', 'Rename', { input: { label: 'Name (up to 16 characters)', value: state.presets[i].name } });
  if (n != null && n.trim()) if (await exclusive('Renaming a preset', () => state.store.presetRename(i, n.slice(0, 16)), refreshPresets)) toast('Preset renamed.', 'ok');
}
async function clearPresets(idx) {
  idx = idx.filter(i => state.presets[i]); if (!idx.length) return;
  const one = idx.length === 1, name = state.presets[idx[0]].name;
  if (!(await ask(one ? `Delete preset ${pad2(idx[0] + 1)}?` : `Delete ${idx.length} presets?`, (one ? `"${name}" is deleted from the pedal.` : `${idx.map(i => pad2(i + 1)).join(', ')} are deleted from the pedal.`) + ' This cannot be undone unless you have a backup. Song parts that use a deleted preset number will play nothing.', 'Delete', { danger: true }))) return;
  if (await exclusive('Deleting a preset', async () => { for (const i of idx) await state.store.presetDelete(i); }, refreshPresets)) { toast(one ? 'Preset deleted.' : `${idx.length} presets deleted.`, 'ok'); lib.checked.clear(); }
}
const slotOptions = skip => [...Array(PRESETS).keys()].filter(k => k !== skip).map(k => [k, `${pad2(k + 1)} · ${state.presets[k] ? state.presets[k].name + ' (replace)' : 'empty'}`]);
async function moveTo(i) {
  const free = [...Array(PRESETS).keys()].find(k => !state.presets[k] && k !== i) ?? (i === 0 ? 1 : 0);
  const pick = await ask(`Move preset ${pad2(i + 1)}`, `"${state.presets[i].name}" goes to the slot you choose; a preset already there takes its place. Song parts that use these numbers play the other preset.`, 'Move', { selects: [{ label: 'To slot', options: slotOptions(i), value: free }] });
  if (pick && pick[0] !== i) { const j = pick[0]; if (await swapPresets(i, j)) { lib.sel = j; lib.checked = new Set([j]); renderPresets(); } }
}
async function duplicateTo(i) {
  const free = [...Array(PRESETS).keys()].find(k => !state.presets[k]);
  if (free === undefined) { toast('Every slot is used. Delete a preset first.', 'bad'); return; }
  const pick = await ask(`Duplicate preset ${pad2(i + 1)}`, `A copy of "${state.presets[i].name}" is written to the slot you choose.`, 'Duplicate', { selects: [{ label: 'To slot', options: slotOptions(i), value: free }] });
  if (!pick) return; const j = pick[0];
  if (state.presets[j] && !(await ask(`Replace preset ${pad2(j + 1)}?`, `"${state.presets[j].name}" is overwritten with the copy.`, 'Replace', { danger: true }))) return;
  if (await exclusive('Duplicating a preset', async () => { const r = await state.store.presetGet(i); if (!r) throw new Error('the preset could not be read'); await state.store.presetPut(j, r); }, refreshPresets)) { lib.sel = j; renderPresets(); toast(`Copied to preset ${pad2(j + 1)}.`, 'ok'); }
}
async function openInEditor(i) { if (i === state.current || await libLoad(i)) go('live'); }
function libDetail() {
  libDetailBuild();
  if (!lib.pending) return;   // a new order not sent: the slots it shows are not the pedal's yet, so nothing else is done to them
  const box = $('lib-detail');
  for (const b of box.querySelectorAll('button')) b.disabled = true;
  box.querySelector('.libdsub')?.after(hx('p', 'libnone', 'Send the new order to the pedal (or discard it) to use these buttons.'));
}
function libDetailBuild() {
  const box = $('lib-detail'), i = lib.sel; box.textContent = '';
  const p = i != null ? state.presets[i] : null;
  if (!state.store) { box.append(hx('p', 'libnone', offlineText())); return; }
  if (i == null) { box.append(hx('p', 'libnone', 'Select a preset to see its chain.')); return; }
  const head = hx('div', 'libdhead');
  head.append(keepName(hx('h2', 'libdname', p ? p.name || '(no name)' : 'Empty slot'), !!p?.name));
  if (p) { const pen = hx('button', 'libicon'); pen.type = 'button'; pen.innerHTML = SVG.pencil; pen.title = 'Rename'; pen.setAttribute('aria-label', `Rename preset ${pad2(i + 1)}`); pen.disabled = !!state.op; pen.onclick = () => renameAt(i); head.append(pen); }
  const at = lib.pending ? lib.pending.indexOf(i) : i;
  box.append(head, hx('div', 'libdsub', at !== i ? `Slot ${i + 1} on GP-5 · goes to ${at + 1}` : `Slot ${i + 1} on GP-5${p ? (i === state.current ? ' · playing now' : '') : ' · empty'}`));
  const acts = hx('div', 'libacts');
  if (!p) {
    box.append(hx('p', 'libnone', 'Nothing is stored in this slot. Import a preset file here, or save a sound to it from the Editor.'));
    const b = hx('button', 'btn primary', 'Import preset here'); b.type = 'button'; b.disabled = !!state.op || $('import-file').disabled; b.onclick = () => { $('import-slot').value = String(i); $('import-file').click(); };
    acts.append(b); box.append(acts); return;
  }
  box.append(hx('h3', 'libdsec', 'Chain'));
  const ul = hx('ul', 'libdchain'), c = libChain(i);
  if (!c) ul.append(hx('li', 'libnone', lib.recs.has(i) ? 'The chain could not be read.' : 'Reading the chain…'));
  else for (const b of c.blocks) {
    if (!b.eff) continue;
    const li = hx('li', b.on ? '' : 'off'), sw = hx('i', 'sw'); sw.style.setProperty('--sq', b.color);
    li.append(sw, hx('span', 'code', b.code), hx('span', 'fx', niceName(b.eff.name)), hx('span', 'val', b.param), hx('i', 'led' + (b.on ? ' on' : ''))); ul.append(li);
  }
  box.append(ul);
  const open = hx('button', 'btn primary', 'Open in Editor'); open.type = 'button'; open.disabled = !!state.op; open.onclick = () => openInEditor(i); acts.append(open);
  const row = hx('div', 'libacts2'); acts.append(row);
  const sub = (txt, fn, label, cls = 'ghost') => { const b = hx('button', 'btn ' + cls, txt); b.type = 'button'; b.disabled = !!state.op; if (label) b.setAttribute('aria-label', label); b.onclick = fn; row.append(b); return b; };
  const moved = j => ok => { if (ok) { lib.sel = j; lib.checked = new Set(); renderPresets(); } };
  sub('Export', () => exportPresets([i]), `Export preset ${pad2(i + 1)}`);
  const rf = sub('Replace from file…', () => { $('import-slot').value = String(i); $('import-file').click(); }, `Replace preset ${pad2(i + 1)} from a preset file`); rf.disabled ||= $('import-file').disabled;
  sub('Duplicate to…', () => duplicateTo(i));
  const up = sub('↑', () => swapPresets(i, i - 1).then(moved(i - 1)), `Move preset ${pad2(i + 1)} up`, 'ghost narrow'); up.disabled ||= i === 0;
  const dn = sub('↓', () => swapPresets(i, i + 1).then(moved(i + 1)), `Move preset ${pad2(i + 1)} down`, 'ghost narrow'); dn.disabled ||= i === PRESETS - 1;
  const del = sub('', () => clearPresets([i]), `Delete preset ${pad2(i + 1)}`, 'danger narrow'); del.innerHTML = SVG.trash;
  box.append(acts);
}
function libSelect(i) {
  lib.sel = i; libPaintSel(); libDetail();
  if (i != null && state.presets[i] && !lib.recs.has(i)) libRead(i).then(() => { if (state.presets[i] && lib.recs.has(i)) { libRefreshRow(i); if (lib.sel === i) libDetail(); } });
}
function libRefreshRow(i) { const tr = $('preset-list').querySelector(`tr[data-i="${i}"]`); if (tr) { tr.replaceWith(libRow(i)); libPaintSel(); } }
$('preset-search').oninput = () => renderPresets();
for (const b of document.querySelectorAll('.libseg button')) b.onclick = () => { lib.filter = b.dataset.f; renderPresets(); };
{
  const tb = $('preset-list'), toggle = i => { if (lib.checked.has(i)) lib.checked.delete(i); else lib.checked.add(i); };
  // Shift+click: every row from the last one pressed to this one is checked; Ctrl / Cmd+click: this row is checked or not
  const range = (a, b) => { const rows = [...tb.querySelectorAll('tr[data-i]')].map(r => Number(r.dataset.i)), x = rows.indexOf(a), y = rows.indexOf(b); return x < 0 || y < 0 ? [b] : rows.slice(Math.min(x, y), Math.max(x, y) + 1); };
  tb.onclick = e => {
    const tr = e.target.closest?.('tr[data-i]'); if (!tr) return; const i = Number(tr.dataset.i);
    if (e.shiftKey && lib.anchor != null) { if (!e.ctrlKey && !e.metaKey) lib.checked.clear(); for (const k of range(lib.anchor, i)) lib.checked.add(k); libSelect(i); libPaintSel(); return; }
    if (e.ctrlKey || e.metaKey || e.target.closest('.libcheck')) toggle(i);
    lib.anchor = i; libSelect(i); libPaintSel();
  };
  tb.addEventListener('mousedown', e => { if (e.shiftKey && e.target.closest?.('tr[data-i]')) e.preventDefault(); });   // no text selection on Shift+click
  tb.ondblclick = e => { const tr = e.target.closest?.('tr[data-i]'); if (!tr || e.target.closest('.libcheck')) return; const i = Number(tr.dataset.i); if (state.presets[i]) libLoad(i); };
  tb.onkeydown = e => {
    const tr = e.target.closest?.('tr[data-i]'); if (!tr) return; const i = Number(tr.dataset.i), rows = [...tb.children], at = rows.indexOf(tr);
    if (e.key === 'Enter') { e.preventDefault(); if (state.presets[i]) libLoad(i); }
    else if (e.key === ' ') { e.preventDefault(); toggle(i); libSelect(i); libPaintSel(); }
    else if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
      e.preventDefault(); const n = rows[at + (e.key === 'ArrowDown' ? 1 : -1)]; if (!n) return;
      if (e.shiftKey) { lib.anchor ??= i; lib.checked.add(i); lib.checked.add(Number(n.dataset.i)); }   // Shift+↑ / ↓ checks as it goes
      else lib.anchor = Number(n.dataset.i);
      n.focus(); libSelect(Number(n.dataset.i)); libPaintSel();
    }
    else if (e.key === 'F2' && state.presets[i]) { e.preventDefault(); renameAt(i); }
    else if (e.key === 'Delete' && state.presets[i] && !state.op) { e.preventDefault(); clearPresets(lib.checked.size ? [...lib.checked] : [i]); }
  };
}
// ---- the order: drag a row onto another place (or Alt+↑ / Alt+↓), then "Send to pedal" ----
function libCanDrag() { return !!state.store && !state.op && lib.filter === 'all' && !($('preset-search').value || '').trim(); }
/** Move the preset at position a to position b in the new order (the ones between shift by one). */
/** The positions that move with the row at position k: every checked row when k is one of them, else k alone. */
function libGroup(k) {
  const order = lib.pending || [...Array(PRESETS).keys()];
  return lib.checked.has(order[k]) && lib.checked.size > 1 ? order.map((o, p) => (lib.checked.has(o) ? p : -1)).filter(p => p >= 0) : [k];
}
/** Move the presets at positions `from` (in their order) to just before position d of the list as it is now (d = 60: the
 *  end); the others close up and keep their order. */
function libMoveRows(from, d) {
  const order = lib.pending ? [...lib.pending] : [...Array(PRESETS).keys()], set = new Set(from);
  const moving = from.map(p => order[p]), rest = order.filter((_, p) => !set.has(p));
  const at = Math.max(0, Math.min(rest.length, order.slice(0, Math.max(0, d)).filter((_, p) => !set.has(p)).length));
  rest.splice(at, 0, ...moving);
  if (rest.join() === order.join()) return;
  lib.pending = rest.every((o, k) => o === k) ? null : rest;
  renderPresets();
  $('preset-list').querySelector(`tr[data-i="${moving[0]}"]`)?.focus();
}
function libOrderBar() {
  const bar = $('lib-order'), P = lib.pending;
  bar.hidden = !P; if (!P) return;
  const moved = P.filter((o, k) => o !== k && state.presets[o]).length;
  $('lib-order-text').textContent = moved === 1 ? '1 preset changes place' : `${moved} presets change place`;
  $('lib-order-sub').textContent = state.mode === 'demo' ? 'Not in the demo yet.' : 'Not on the pedal yet.';
  $('lib-order-send').textContent = state.mode === 'demo' ? 'Apply' : 'Send to pedal';
  $('lib-order-send').disabled = $('lib-order-discard').disabled = !!state.op || !state.store;
}
$('lib-order-discard').onclick = () => { lib.pending = null; renderPresets(); };
$('lib-order-send').onclick = () => sendOrder();
async function sendOrder() {
  const order = lib.pending, s = state.store; if (!order || !s) return;
  const demo = state.mode === 'demo', moved = order.filter((o, k) => o !== k && state.presets[o]).length, at = [];
  order.forEach((o, k) => { at[o] = k; });
  if (!(await ask(demo ? 'Apply the new order?' : 'Send the new order to the pedal?', `${moved} preset${moved === 1 ? '' : 's'} change${moved === 1 ? 's' : ''} place${demo ? ' in the demo.' : ' on the GP-5. Song parts in the setlist follow their presets to the new numbers. A backup first is a good idea: a failed write is undone, but a backup is the sure way back.'}`, demo ? 'Apply' : 'Send to pedal'))) return;
  let songs = 0;
  const ok = await exclusive('Reordering presets', async () => {
    await s.presetReorder(order);
    if (demo) return;
    // the setlists play preset numbers: each part keeps playing its preset at its new number
    try {
      const sl = new SetlistStore(s), data = await sl.read();
      for (const song of data.songs) for (const part of song.parts) if (at[part.preset] !== part.preset) { part.preset = at[part.preset]; songs++; }
      if (songs) await sl.write(data);
    } catch (e) { if (songs) throw new Error(`the presets moved, but the setlist could not follow: ${e.message || e}`); }
  }, refreshPresets);
  if (!ok) return;
  if (lib.sel != null) lib.sel = at[lib.sel];
  lib.checked.clear(); lib.pending = null; renderPresets();
  toast(`New order ${demo ? 'applied' : 'sent to the pedal'}${songs ? `; ${songs} song part${songs === 1 ? '' : 's'} renumbered` : ''}.`, 'ok');
}
{
  const tb = $('preset-list'), posOf = tr => Number(tr.dataset.at);
  let from = null;
  const clear = () => tb.querySelectorAll('.dropbefore, .dropafter').forEach(r => r.classList.remove('dropbefore', 'dropafter'));
  tb.addEventListener('dragstart', e => {
    const tr = e.target.closest?.('tr[data-i]'); if (!tr || !libCanDrag()) { e.preventDefault(); return; }
    from = libGroup(posOf(tr));
    for (const p of from) tb.querySelector(`tr[data-at="${p}"]`)?.classList.add('dragging');
    e.dataTransfer.effectAllowed = 'move'; e.dataTransfer.setData('text/plain', from.join());
    if (from.length > 1) {   // what is dragged: "3 presets" under the pointer
      const tag = hx('div', 'libdragtag', `${from.length} presets`); document.body.append(tag);
      e.dataTransfer.setDragImage(tag, -12, -8); setTimeout(() => tag.remove());
    }
  });
  tb.addEventListener('dragover', e => {
    const tr = e.target.closest?.('tr[data-i]'); if (from == null || !tr) return;
    e.preventDefault(); e.dataTransfer.dropEffect = 'move';
    const r = tr.getBoundingClientRect(), after = e.clientY > r.top + r.height / 2;
    clear(); tr.classList.add(after ? 'dropafter' : 'dropbefore');
  });
  tb.addEventListener('drop', e => {
    const tr = e.target.closest?.('tr[data-i]'); if (from == null || !tr) return;
    e.preventDefault();
    const r = tr.getBoundingClientRect(), after = e.clientY > r.top + r.height / 2, a = from;
    from = null; clear();
    libMoveRows(a, posOf(tr) + (after ? 1 : 0));
  });
  tb.addEventListener('dragend', () => { from = null; clear(); tb.querySelectorAll('.dragging').forEach(r => r.classList.remove('dragging')); });
  tb.addEventListener('keydown', e => {
    if (!e.altKey || (e.key !== 'ArrowUp' && e.key !== 'ArrowDown') || !libCanDrag()) return;
    const tr = e.target.closest?.('tr[data-i]'); if (!tr) return;
    e.preventDefault(); e.stopImmediatePropagation();
    const g = libGroup(posOf(tr)), first = g[0], last = g[g.length - 1];
    if (e.key === 'ArrowUp' ? first > 0 : last < PRESETS - 1) libMoveRows(g, e.key === 'ArrowUp' ? first - 1 : last + 2);
  }, true);
}
$('lib-all').onchange = () => { const on = $('lib-all').checked; for (const i of libShown()) { if (on) lib.checked.add(i); else lib.checked.delete(i); } libPaintSel(); };
$('lib-export').onclick = () => exportPresets([...lib.checked].filter(i => state.presets[i]).sort((a, b) => a - b));
$('lib-clear').onclick = () => clearPresets([...lib.checked].sort((a, b) => a - b));
$('lib-move').onclick = () => { const i = [...lib.checked][0]; if (i != null && state.presets[i]) moveTo(i); };
$('backup-card').onclick = () => { if (!$('backup').disabled) $('backup').click(); };
function libHead() {
  let when = null; try { when = localStorage.getItem('frost.lastBackup'); } catch {}
  const d = when ? new Date(when) : null, last = $('lib-last');
  last.hidden = !d || isNaN(d);
  if (!last.hidden) { last.textContent = ''; last.append('Last backup ', hx('b', '', d.toLocaleDateString(undefined, { day: 'numeric', month: 'short', year: 'numeric' }))); }
  $('lib-count').textContent = state.store ? `${Object.keys(state.presets).length} of ${PRESETS} slots used` : '';
}
/** Swap presets i and j (either may be empty; a move to an empty slot is a swap with it). The list changes at once, the pedal follows. */
function swapPresets(i, j) {
  const s = state.store, a = state.presets[i], b = state.presets[j];
  return exclusive('Moving a preset', async () => {
    if (b) state.presets[i] = b; else delete state.presets[i];
    if (a) state.presets[j] = a; else delete state.presets[j];
    libSwapCache(i, j); renderPresets();
    await s.presetSwap(i, j);
  }, refreshPresets);
}
function renderPresets() {
  libSeen();
  const s = state.store, used = Object.keys(state.presets).length, idx = s ? libShown() : [], tb = $('preset-list'), q = ($('preset-search').value || '').trim();
  if (!s) lib.sel = null;
  for (const i of [...lib.checked]) if (!state.presets[i]) lib.checked.delete(i);
  if (s && (lib.sel == null || lib.sel >= PRESETS)) lib.sel = state.current != null && state.presets[state.current] ? state.current : Object.keys(state.presets).map(Number).sort((a, b) => a - b)[0] ?? null;
  tb.textContent = '';
  if (!idx.length) {
    const tr = hx('tr', 'libempty'), td = hx('td', '', !s ? offlineText() : q ? `No preset matches "${q}".` : !used ? 'No presets yet. Save one from the Editor or on the pedal: PRESETS → SAVE.' : 'Nothing to show.');
    td.colSpan = 5; tr.append(td); tb.append(tr);
  } else for (const i of idx) tb.append(libRow(i));
  $('presets-summary').textContent = s ? `${used} used, ${PRESETS - used} empty` : 'Not connected';
  for (const b of document.querySelectorAll('.libseg button')) b.setAttribute('aria-pressed', b.dataset.f === lib.filter);
  $('preset-search').disabled = !s;
  libHead(); libPaintSel(); libDetail(); usage.update(s, state.presets);
  if (!s) return;
  const want = state.mode === 'demo' ? Object.keys(state.presets).map(Number) : lib.sel != null && state.presets[lib.sel] ? [lib.sel] : [];
  for (const i of want) if (!lib.recs.has(i)) libRead(i).then(() => { if (state.store && lib.recs.get(i)) { libRefreshRow(i); if (i === lib.sel) libDetail(); } });
}
function fillPresetSlots() {
  for (const id of ['save-slot', 'import-slot']) {
    const sel = $(id), keep = sel.value; sel.textContent = '';
    for (let i = 0; i < PRESETS; i++) sel.add(new Option(`${pad2(i + 1)} · ${state.presets[i] ? state.presets[i].name + ' (replace)' : 'empty'}`, i));
    const current = state.current ?? null, free = [...Array(PRESETS).keys()].find(i => !state.presets[i]);
    sel.value = keep !== '' && sel.querySelector(`option[value="${keep}"]`) ? keep : String(id === 'save-slot' && current != null && current < PRESETS ? current : (free ?? 0));
  }
  const i = Number($('save-slot').value);
  if (!$('save-name').dataset.edited) $('save-name').value = state.presets[i]?.name || `PRESET ${pad2(i + 1)}`;
}
$('save-slot').onchange = () => { delete $('save-name').dataset.edited; fillPresetSlots(); };
$('save-name').oninput = () => { $('save-name').value = $('save-name').value.replace(/[^\x20-\x7e]/g, ''); $('save-name').dataset.edited = '1'; };
async function savePresetTo(i, name, confirm = true, verify = false) {
  const old = state.presets[i], shown = name.replace(/[^ -~]/g, '?');
  if (confirm && !(await ask(`Save as preset ${pad2(i + 1)}?`, `The current sound is saved ${state.mode === 'demo' ? 'in the demo (this page only)' : 'on the pedal'} as "${shown}"${old ? `, replacing "${old.name}"` : ''}.`, 'Save'))) return false;
  let aborted = false;
  const ok = await exclusive('Saving a preset', async () => {
    if (verify) {   // the quick save is unconfirmed: make sure the pedal is still on the slot the page shows
      const now = await pedalCurrent();
      if (now !== i) { aborted = true; if (now != null) pedalSwitched(now); else toast('Could not confirm which preset the pedal is on. Nothing was saved.', 'bad'); return; }
    }
    await live.live.savePreset(i, name); state.dirty = false; clearPartial(); renderDirty(); delete $('save-name').dataset.edited;
  }, refreshPresets);
  if (ok && !aborted) toast(verify ? `Saved to ${pad2(i + 1)} ${shown}.` : `Saved as preset ${pad2(i + 1)}.`, 'ok');
  return ok && !aborted;
}
/** Save to slot NN: the current preset goes back to its own slot, under its own name. */
$('save-preset').onclick = async () => {
  if (state.fresh) {   // a new preset: the first free slot (nothing there to replace), named NEW PRESET
    const f = freeSlot(); if ($('save-preset').disabled || f === undefined) return;
    if (await savePresetTo(f, 'NEW PRESET', false)) { state.fresh = false; state.current = f; renderPresetNav(); updateButtons(); }
    return;
  }
  const i = state.current;
  if ($('save-preset').disabled || state.partial || i == null || !(state.presets[i] || stepsEmpty())) return;
  const name = (state.presets[i]?.name || `PRESET ${pad2(i + 1)}`).slice(0, 16);
  // a stored name the pedal protocol cannot carry back (non-ASCII) would silently become "?": ask first
  savePresetTo(i, name, /[^ -~]/.test(name), true);
};
/** Save as...: another slot and/or name (asks before it replaces anything). */
function saveAsOpen(on) {
  const box = $('save-as'); if (box.hidden === !on) return;
  box.hidden = !on; $('save-as-toggle').setAttribute('aria-expanded', on);
  if (!on) return;
  const free = [...Array(PRESETS).keys()].find(k => !state.presets[k]);
  if (free !== undefined) { $('save-slot').value = String(free); delete $('save-name').dataset.edited; }
  fillPresetSlots(); $('save-name').focus(); $('save-name').select();
}
$('save-as-toggle').onclick = () => saveAsOpen($('save-as').hidden);
$('save-as-go').onclick = async () => {
  const i = Number($('save-slot').value), name = ($('save-name').value.trim() || `PRESET ${pad2(i + 1)}`).slice(0, 16);
  if (await savePresetTo(i, name)) saveAsOpen(false);
};
$('savebox').addEventListener('keydown', e => { if (e.key === 'Escape' && !$('save-as').hidden) { e.stopPropagation(); saveAsOpen(false); $('save-as-toggle').focus(); } });
document.addEventListener('pointerdown', e => { if (!$('save-as').hidden && !$('savebox').contains(e.target)) saveAsOpen(false); });
// Ctrl+S saves to the current slot; Ctrl+[ and Ctrl+] step to the previous and next preset (not while typing).
document.addEventListener('keydown', e => {
  if (!(e.ctrlKey || e.metaKey) || e.altKey || $('view-live').hidden || !live.attached || document.querySelector('dialog[open]')) return;
  const bracket = e.key === '[' || e.code === 'BracketLeft' ? -1 : e.key === ']' || e.code === 'BracketRight' ? 1 : 0;
  if (e.key.toLowerCase() === 's' && !e.shiftKey) {
    e.preventDefault(); if (e.repeat) return;
    if (!$('save-as').hidden) { if (!$('save-as-go').disabled) $('save-as-go').click(); }   // the Save as panel is open: Ctrl+S means that save (it asks first)
    else if (state.dirty && !state.partial && !$('save-preset').disabled) $('save-preset').click();
  }
  else if (bracket && !e.shiftKey && !e.target.closest?.('input, select, textarea, [contenteditable="true"]')) {
    e.preventDefault();
    if (e.repeat || state.op || !state.store) return;
    const i = presetStep(bracket); if (i != null) loadPreset(i);
  }
});
/* AMP models and cabinets included in a preset file: where each goes by default
 * (the number already holding the identical file, else its own number when
 * empty, else the first empty number, else its own number, replacing) and the
 * choices offered. `stored` is state.models (MODEL n at n) or state.cabs (CAB n
 * at n-1). */
// MODEL 1..63; CAB 1..63, or 1..42 on nine-slot pedals.
const numbers = a => [...Array(a.kind === 'CAPTURE' ? CAPTURES : a.kind === 'CAB' && state.store ? state.store.irSlots : 63).keys()].map(k => k + 1);
const sameFile = (a, s) => !!s && s.crc === a.crc && s.label === a.name;
function importTarget(a) {
  const at = n => a.stored[a.at(n)];
  const list = numbers(a);
  return list.find(n => sameFile(a, at(n))) ?? (!at(a.number) && list.includes(a.number) ? a.number : list.find(n => !at(n)) ?? list[list.length - 1]);
}
const fileTag = (kind, n) => `${kind} ${pad2(n)}`;
function importOptions(a) {
  return numbers(a).map(n => {
    const s = a.stored[a.at(n)], what = !s ? 'empty' : sameFile(a, s) ? `${s.label} (already here)` : `${s.label || '(no name)'} (replace)`;
    return [n, `${fileTag(a.kind, n)} · ${what}`];
  });
}
$('import-file').onchange = async e => {
  const f = e.target.files[0]; e.target.value = ''; if (!f || !state.store) return;
  let file;
  try { file = parsePresetFile(await f.text()); } catch (err) { toast(`${f.name}: ${err.message}`, 'bad'); return; }
  const i = Number($('import-slot').value), old = state.presets[i], name = file.name;
  if (file.native && !nativeStore()) { toast(`${f.name}: this preset was saved by the 48 kHz firmware with native NAM. Regular Frost cannot play it.`, 'bad'); return; }
  if (nativeStore()) { file.models = []; file.used.models = []; }   // FCM models: a NAM block of regular Frost has no capture here
  const items = [...file.models.map(a => ({ ...a, kind: 'MODEL', stored: state.models, at: n => n, crc: recordCrc(a.record) })),
                 ...file.cabs.map(a => ({ ...a, kind: 'CAB', stored: state.cabs, at: n => n - 1, crc: recordCrc(a.record) })),
                 ...file.captures.map(a => ({ ...a, kind: 'CAPTURE', stored: state.models, at: n => n }))];
  const missing = [...file.used.models.filter(n => !file.models.some(a => a.number === n)).map(n => `MODEL ${pad2(n)}`),
                   ...file.used.cabs.filter(n => !file.cabs.some(a => a.number === n)).map(n => `CAB ${pad2(n)}`),
                   ...file.used.captures.filter(n => !file.captures.some(a => a.number === n)).map(n => `CAPTURE ${pad2(n)}`)];
  let text = old ? `This replaces "${old.name}" on the pedal.` : 'The preset is written to the pedal.';
  if (items.length) text += `\nChoose where to store the ${items.length > 1 ? 'files' : 'file'} that came with it. Replacing a used number changes every preset that uses it.`;
  if (missing.length) text += `\nNot included in the file: ${missing.join(', ')}. The preset plays whatever this pedal has at ${missing.length > 1 ? 'those numbers' : 'that number'}.`;
  const selects = items.map(a => ({ label: `${({ MODEL: 'AMP model', CAPTURE: 'NAM capture' })[a.kind] || 'Cabinet'} "${a.name}" (was ${fileTag(a.kind, a.number)})`, options: importOptions(a), value: importTarget(a) }));
  let picked;
  for (;;) {
    const replacing = items.some((a, k) => { const s = a.stored[a.at(selects[k].value)]; return s && !sameFile(a, s); });
    picked = await ask(`Import "${name}" as preset ${pad2(i + 1)}?`, text, 'Import', { danger: !!old || replacing, selects: items.length ? selects : null });
    if (!picked) return;
    if (picked === true) { picked = []; break; }
    picked.forEach((v, k) => { selects[k].value = v; });
    const clash = items.find((a, k) => items.some((b, m) => m !== k && b.kind === a.kind && picked[m] === picked[k]));
    if (!clash) break;
    toast(`Two files cannot share ${fileTag(clash.kind, picked[items.indexOf(clash)])}. Choose different numbers.`, 'bad');
  }
  const models = {}, cabs = {}, captures = {}, by = { MODEL: models, CAB: cabs, CAPTURE: captures };
  items.forEach((a, k) => { by[a.kind][a.number] = { to: picked[k], write: !sameFile(a, a.stored[a.at(picked[k])]) }; });
  const placed = items.map((a, k) => fileTag(a.kind, picked[k]));
  if (await exclusive('Importing a preset', () => state.store.presetImport(i, file, models, cabs, undefined, captures), items.length ? refreshAll : refreshPresets))
    toast(`"${name}" is now preset ${pad2(i + 1)}${placed.length ? ' (' + placed.join(', ') + ')' : ''}.`, 'ok');
};
function save(bytes, name) { const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob([bytes])); a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 2000); }
$('backup').onclick = () => exclusive('Backing up', async () => {
  $('backup-state').textContent = 'Reading everything from the pedal…';
  try { save(new TextEncoder().encode(await state.store.backup()), `frost-${new Date().toISOString().slice(0, 10)}.frostbackup`); $('backup-state').textContent = 'Backup saved to your downloads.'; try { localStorage.setItem('frost.lastBackup', new Date().toISOString()); } catch {} libHead(); toast('Backup saved.', 'ok'); }
  catch (e) { $('backup-state').textContent = 'Backup failed: ' + (e.message || e); throw e; }
});
$('restore-file').onchange = async e => {
  const f = e.target.files[0]; e.target.value = ''; if (!f || !state.store) return;
  if (!(await ask(`Restore "${f.name}"?`, `This replaces all presets, ${nativeStore() ? 'NAM captures (when the backup is from this firmware)' : 'AMP models'}, cabinets and any included settings/setlist on the pedal with the ones in the backup.`, 'Restore', { danger: true }))) return;
  await exclusive('Restoring a backup', async () => {
    try { await state.store.restore(await f.text(), t => { $('backup-state').textContent = t; }); $('backup-state').textContent = 'Restored.'; toast('Backup restored.', 'ok'); }
    catch (err) { $('backup-state').textContent = 'Restore failed: ' + (err.message || err); throw err; }
  });
};

// ---------- enable/disable with reasons ----------
async function detectInstalledFrost() {
  const idle = () => state.mode === 'off' && !state.op && !isBusy();
  if (state.checking || !idle()) return;
  state.checking = true; updateButtons();
  try {
    const found = await detectFrost(navigator, idle);
    if (idle()) state.detectedFrost = found;
  } finally { state.checking = false; showStatus(); updateButtons(); }
}
function updateButtons() {
  const on = !!state.store, hw = hardware(), op = state.op || (isBusy() ? 'firmware' : null), conv = !!state.worker;
  const offline = state.mode === 'demo' ? 'The demo cannot write. Connect a pedal running Frost.' : 'Connect a pedal running Frost to write.';
  const why = (id, text) => { $(id).textContent = text || ''; };
  const returning = state.detectedFrost || state.mode === 'frost';
  $('connect').disabled = !!op || state.checking || state.mode === 'connecting';
  $('connect').textContent = state.mode === 'frost' ? 'Reconnect' : 'Connect GP-5';
  $('connect').className = 'btn ' + (returning ? 'primary' : 'ghost');
  $('install-start').hidden = returning;
  for (const b of document.querySelectorAll('[data-connect-ble]')) {
    b.hidden = !BlePedal.supported() || state.mode === 'frost';
    b.disabled = $('connect').disabled;
  }
  $('onboarding-title').textContent = returning ? 'Frost detected on your GP-5' : 'Start by installing Frost';
  $('onboarding-install').hidden = $('onboarding-install-note').hidden = returning;
  $('onboarding-intro').hidden = returning;
  $('onboarding-existing').classList.toggle('onboarding-existing', !returning);
  const welcomeConnect = document.querySelector('[data-connect]');
  welcomeConnect.disabled = $('connect').disabled;
  welcomeConnect.textContent = returning ? 'Connect GP-5' : 'Already installed? Connect GP-5';
  welcomeConnect.className = 'btn ' + (returning ? 'primary' : 'ghost');
  $('demo').disabled = !!op || state.checking;
  const single = conv && !queueBusy(), formIdle = !state.nam && !state.record && queue.length > 0;   // the form's own conversion; the form unused beside a queue
  $('amp-convert').disabled = !state.nam || conv || !!state.record; $('amp-cancel').hidden = !single;
  $('amp-download').hidden = !(state.converted && state.record) || single;
  $('amp-convert').hidden = !state.nam;
  $('amp-fields').hidden = $('amp-actions').hidden = formIdle;
  $('amp-training').hidden = $('amp-bake').hidden = !state.nam && !queue.length;
  $('amp-conversion-note').hidden = !state.nam && !queue.length;
  $('model-file').disabled = !!op;
  $('model-import').disabled = !!op;
  for (const prefix of ['amp', 'cab']) {
    $(prefix + '-import').inert = !!op;
    $(prefix + '-use').disabled = !!op;
  }
  $('train-file').disabled = conv; $('train-pick').classList.toggle('disabled', conv); $('train-clear').disabled = conv;
  $('bake-file').disabled = conv; $('bake-pick').classList.toggle('disabled', conv); $('bake-clear').disabled = conv;
  $('amp-write').disabled = !hw || !state.record || single || !!op;
  why('amp-why', !state.record ? '' : !hw ? offline : op ? `Waiting for "${op}" to finish.` : '');
  $('cab-write').disabled = !hw || !state.cab || !!op;
  why('cab-why', !state.cab ? '' : !hw ? offline : op ? `Waiting for "${op}" to finish.` : '');
  $('backup').disabled = !hw || !!op;
  $('save-slot').disabled = $('save-name').disabled = !on || !!state.compare;
  $('import-label').classList.toggle('disabled', !hw || !!op); $('import-file').disabled = !hw || !!op;
  $('restore-label').classList.toggle('disabled', !hw || !!op);
  $('restore-file').disabled = !hw || !!op;
  $('live-panel').inert = !!op;
  $('chain-strip').inert = $('inspector').inert = !!state.compare;   // playing the saved version: nothing to edit
  $('setlist-editor').inert = !!op;
  for (const b of document.querySelectorAll('.library .btn')) b.disabled = !!op || b.dataset.off === '1';
  queueButtons(hw, op, offline);   // after the line above: a queued Write also needs the pedal
  nativeLibrary.render();
  renderPresetNav();
}
renderLists(); setLivePanel(); updateButtons();
if (new URLSearchParams(location.search).has('demo')) demo(false);
else detectInstalledFrost();
addEventListener('focus', () => detectInstalledFrost());

// ---------- Color skins: title bar, heading title and status bar wiring ----------
const isColorSkin = () => document.documentElement.dataset.skin === 'color';   // the Color skins' title bar
/** The big "NN Name" line of the editor heading (Color skins), copied from the preset switcher. */
function studioTitle() {
  const n = $('preset-nav-num'), m = $('preset-nav-name');
  $('studio-title-num').textContent = n.hidden ? '' : n.textContent;
  $('studio-title-name').textContent = m.textContent;
}
/** The device text of the status bar (Color skins). */
function studioDevice() {
  $('studio-device').textContent = state.mode === 'demo' ? 'Simulated GP-5' : state.mode === 'frost' ? 'GP-5 · Frost' : 'No pedal connected';
}
/** In the Color skins the preset switcher lives in the title bar; every other skin keeps it in the editor heading. */
function placePresetNav() {
  const nav = $('preset-nav'), slot = $('studio-preset-slot'), home = document.querySelector('#view-live .headingbuttons');
  if (isColorSkin()) { if (nav.parentElement !== slot) slot.append(nav); }
  else if (nav.parentElement !== home) home.prepend(nav);
}
/** Color skins title bar: the preset name takes the room left between the switcher's start and the right-hand buttons
 *  (a 24px gap kept), so the name is cut only when the window really is too narrow. */
function fitPresetNav() {
  const nav = $('preset-nav'), right = document.querySelector('.topright');
  if (!isColorSkin() || !right || nav.hidden) { nav.style.removeProperty('--namew'); return; }
  const name = $('preset-nav-open'), rest = nav.getBoundingClientRect().width - name.getBoundingClientRect().width;
  const room = right.getBoundingClientRect().left - 24 - nav.getBoundingClientRect().left - rest;
  nav.style.setProperty('--namew', `${Math.max(96, Math.min(300, Math.floor(room)))}px`);
}
new MutationObserver(() => { placePresetNav(); fitPresetNav(); }).observe(document.documentElement, { attributes: true, attributeFilter: ['data-skin'] });
addEventListener('resize', fitPresetNav);
if (typeof ResizeObserver === 'function') { const ro = new ResizeObserver(fitPresetNav); const tr = document.querySelector('.topright'); if (tr) ro.observe(tr); }
placePresetNav(); studioTitle(); studioDevice(); fitPresetNav();
$('studio-search').onclick = () => {
  const nav = $('preset-nav');
  if (nav.hidden) return toast('Connect a pedal or open the demo to search presets.');
  if ($('view-live').hidden) { history.replaceState(null, '', '#live'); show('live'); }   // search lives on the Editor
  if (pick.el.hidden) $('preset-nav-open').click(); else pick.search.focus();
};
// Ctrl+K opens the preset list (Color skins), not while typing.
document.addEventListener('keydown', e => {
  if (!isColorSkin() || !(e.ctrlKey || e.metaKey) || e.altKey || e.shiftKey || e.key.toLowerCase() !== 'k') return;
  if (e.target.closest?.('input, select, textarea, [contenteditable="true"]') || document.querySelector('dialog[open]')) return;
  e.preventDefault(); $('studio-search').click();
});
