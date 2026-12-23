// Metronome page: a standalone click, outside the Looper (web/metronome.js holds the timing and the scheduling;
// the looper is untouched). The controls keep the looper tempo panel's shape and words (BPM, beats, click
// volume, TAP); the sound goes to the browser's default output, or to a chosen one when the browser can set
// it (AudioContext.setSinkId), so the clicks can play through the GP-5's USB output. It keeps playing while
// another page is shown (only the beat dots wait for this page to be seen again).
//
// Drum loops live here too: drop WAV/MP3 files (or pick them), hear one in time with the clicks from beat 1.
// The built-in patterns are in drum_patterns.js, played by the looper's synthesized kit: adding one renders it
// here in the browser and keeps it in the same loop library at its own tempo and signature, ready from beat 1.
// They are stored in this browser's IndexedDB (the looper's database, under mtloop keys, beside its session),
// with their name, tempo and original bytes, so they are still here next visit. A loop's tempo comes from its
// file name ("80 BPM") when it has one, otherwise it is estimated from its length (whole 4/4 bars, closest
// to 100 BPM) and can be corrected by hand. The tempo itself is the app-wide one (web/tempo.js).
import { MetronomeScheduler, normalizeSettings, clampBpm, clampLoopBpm, clampVolume, guessLoopBpm, effectiveLoopTiming, supportsSinkId, LOOP_MODE_FOLLOW_BPM, LOOP_MODE_FOLLOW_LOOP } from './metronome.js?v=1.19.0';
import { tempo as globalTempo } from './tempo.js?v=1.19.0';
import { DRUM_PATTERNS as DRUM_LIBRARY, renderPattern, wavBytes } from './drum_patterns.js?v=1.19.0';
const libId = entry => `pattern:${entry.name}`;

const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
const SETTINGS_KEY = 'frost.metronome';
const GP5 = /GP-5|Open FW|OpenGP5/i;
// Drum loops in IndexedDB: the looper's own database and store (looper_view.js), our keys beside its session.
const DB = 'frost', STORE = 'looper', LOOP_INDEX_KEY = 'mtloops:index';
const loopKey = id => `mtloop:${id}`;
function idb() { return new Promise((ok, no) => { const r = indexedDB.open(DB, 1); r.onupgradeneeded = () => r.result.createObjectStore(STORE); r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error); }); }
async function idbPut(key, value) { const db = await idb(); return new Promise((ok, no) => { const tx = db.transaction(STORE, 'readwrite'); tx.objectStore(STORE).put(value, key); tx.oncomplete = () => ok(); tx.onerror = () => no(tx.error); }); }
async function idbGet(key) { const db = await idb(); return new Promise((ok, no) => { const r = db.transaction(STORE).objectStore(STORE).get(key); r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error); }); }
async function idbDel(key) { const db = await idb(); return new Promise((ok, no) => { const tx = db.transaction(STORE, 'readwrite'); tx.objectStore(STORE).delete(key); tx.oncomplete = () => ok(); tx.onerror = () => no(tx.error); }); }
const AUDIO_FILE = /\.(wav|mp3|ogg|m4a|flac)$/i;

export class MetronomeView {
  /** hooks: toast(text, kind), tempoStore (defaults to the app-wide tempo in web/tempo.js) */
  constructor(root, hooks = {}) {
    this.root = root; this.hooks = hooks;
    this.tempoStore = hooks.tempoStore || globalTempo;
    let saved = {};
    try { saved = JSON.parse(localStorage.getItem(SETTINGS_KEY) || '{}'); } catch { saved = {}; }
    this.settings = normalizeSettings({ ...saved, bpm: this.tempoStore.bpm });
    this.sinkId = typeof saved.sinkId === 'string' ? saved.sinkId : '';
    this.scheduler = new MetronomeScheduler({ settings: this.settings, sinkId: this.sinkId });
    this.loopMode = saved.loopMode === LOOP_MODE_FOLLOW_BPM ? LOOP_MODE_FOLLOW_BPM : LOOP_MODE_FOLLOW_LOOP;
    this.loopVolume = saved.loopVolume === undefined ? 0.8 : clampVolume(saved.loopVolume);
    this.clickOn = saved.clickOn === undefined ? true : !!saved.clickOn;
    this.scheduler.clickOn = this.clickOn;
    this.loops = [];
    this.selectedLoopId = typeof saved.selectedLoopId === 'string' ? saved.selectedLoopId : null;
    this.loopBuffers = new Map();
    this._settingTempo = false;
    this.raf = null;
    this.build(); this.renderDots(); this.showSettings(); this.renderStart(); this.renderLoops(); this.renderLibrary();
    this.refreshDevices();
    this.loadLoops();
    // One global tempo: a change made on the Editor or the Looper lands here (and ours goes out in apply/tap).
    this.tempoStore.subscribe(bpm => this._onGlobalTempo(bpm));
    this.tempoStore.subscribeSend(on => { const c = this.q('sendpedal'); if (c) c.checked = on; });
    try { navigator.mediaDevices?.addEventListener?.('devicechange', () => this.refreshDevices()); } catch { /* unsupported */ }
  }
  q(role) { return this.root.querySelector(`[data-role="${role}"]`); }
  /** Whether the browser lets the page choose the output device (Chrome's AudioContext.setSinkId). */
  get sinkSupported() {
    return supportsSinkId(globalThis.AudioContext?.prototype) || supportsSinkId(globalThis.webkitAudioContext?.prototype);
  }
  build() {
    this.root.innerHTML = `
      <div class="mtstage panel pad">
        <div class="mttop">
          <div class="mtbpm"><output class="mtbpmbig" data-role="bpmbig">100</output><span>BPM</span></div>
          <div class="mtbeats" data-role="dots" aria-hidden="true"></div>
        </div>
        <div class="mtbeatlabel" data-role="beatlabel" role="status">Ready</div>
        <div class="mtactions">
          <button class="btn primary" type="button" data-role="start">Start</button>
          <button class="btn ghost mttap" type="button" data-role="tap" title="Tap the tempo: the average of the last taps sets the BPM">TAP</button>
        </div>
      </div>
      <fieldset class="ctlpanel mtsettings"><legend>Metronome</legend>
        <div class="lptemporow">
          <label><span class="ctllabel">BPM</span><input type="number" min="40" max="240" step="1" data-role="bpm"></label>
          <label class="mtbpmrange"><span class="ctllabel">Tempo</span><input type="range" min="40" max="240" step="1" data-role="bpmrange"></label>
        </div>
        <div class="lptemporow">
          <label><span class="ctllabel">Beats per bar</span><select data-role="beats"></select></label>
          <label class="lpcheck mtcheck"><input type="checkbox" data-role="accent"> Accent beat 1</label>
        </div>
        <label class="mtvol"><span class="ctllabel">Click volume</span><input type="range" min="0" max="1" step="0.05" data-role="volume"><output data-role="volv"></output></label>
        <label data-role="outrow" hidden><span class="ctllabel">Click output</span><select data-role="out"></select></label>
        <label class="lpcheck mtcheck"><input type="checkbox" data-role="sendpedal"> Send tempo to pedal</label>
        <p class="ctlnote">On: a tempo change is tapped to the pedal (two taps), setting every delay and modulation rate to the tap note. Clicks keep playing on other pages; hear them through the GP-5 by choosing its USB output above.</p>
      </fieldset>
      <fieldset class="ctlpanel mtlibrary"><legend>Built-in drum patterns</legend>
        <div class="mtloopcontrols">
          <div class="mtloopmodes" role="group" aria-label="Loop tempo mode">
            <label class="lpcheck mtcheck"><input type="radio" name="mtloopmode" value="follow-loop" data-role="modefollowloop"> Follow the loop</label>
            <label class="lpcheck mtcheck"><input type="radio" name="mtloopmode" value="follow-bpm" data-role="modefollowbpm"> Follow the BPM</label>
          </div>
          <label class="lpcheck mtcheck"><input type="checkbox" data-role="clickon"> Click</label>
          <label class="mtvol mtloopvol"><span class="ctllabel">Loop volume</span><input type="range" min="0" max="1" step="0.05" data-role="loopvolume"><output data-role="loopvolv"></output></label>
        </div>
        <p class="ctlnote" data-role="loopnote"></p>
        <div class="mtlibgroups" data-role="libgroups"></div>
      </fieldset>`;
    const beats = this.q('beats');
    for (let i = 1; i <= 12; i++) beats.add(new Option(String(i), String(i)));
    const bpm = this.q('bpm');
    bpm.oninput = e => {                        // while typing, only the slider follows; the field commits on change
      const n = Number(e.target.value);
      if (e.target.value.trim() && Number.isFinite(n)) this.q('bpmrange').value = clampBpm(n);
    };
    bpm.onchange = e => { e.target.value = clampBpm(e.target.value); this.apply({ bpm: e.target.value }); };
    this.q('bpmrange').oninput = e => this.apply({ bpm: Number(e.target.value) });
    beats.onchange = e => { this.apply({ beats: Number(e.target.value) }); this.renderDots(); this.showBeat(-1); };
    this.q('accent').onchange = e => this.apply({ accent: e.target.checked });
    this.q('volume').oninput = e => this.apply({ volume: Number(e.target.value) });
    this.q('sendpedal').onchange = e => this.tempoStore.setSendToPedal(e.target.checked);
    this.q('tap').onclick = () => {
      const bpm2 = this.scheduler.tap(performance.now());
      if (bpm2 !== null) { this.settings = this.scheduler.settings; this.save(); this.showSettings(); this._pushTempo(); }
    };
    this.q('start').onclick = () => this.toggle();
    this.q('out').onchange = async e => {
      this.sinkId = e.target.value; this.save();
      try {
        if (!await this.scheduler.setSinkId(this.sinkId)) this.hooks.toast?.('This browser cannot change the output while the metronome plays. Stop it, choose again, then Start.', 'bad');
      } catch (err) { this.hooks.toast?.(`Could not use that output: ${err.message || err}`, 'bad'); }
    };
    // ---- how the picked pattern follows the tempo (the library below; a click on a row plays it) ----
    this.q('modefollowloop').onchange = e => { if (e.target.checked) this.setLoopMode(LOOP_MODE_FOLLOW_LOOP); };
    this.q('modefollowbpm').onchange = e => { if (e.target.checked) this.setLoopMode(LOOP_MODE_FOLLOW_BPM); };
    this.q('clickon').onchange = e => this.setClickOn(e.target.checked);
    this.q('loopvolume').oninput = e => this.setLoopVolume(Number(e.target.value));
  }
  save() {
    try {
      localStorage.setItem(SETTINGS_KEY, JSON.stringify({
        ...this.settings, sinkId: this.sinkId, selectedLoopId: this.selectedLoopId,
        loopMode: this.loopMode, loopVolume: this.loopVolume, clickOn: this.clickOn,
      }));
    } catch { /* private mode */ }
  }
  /** Our tempo change, out to the one global BPM (the subscriber below ignores our own echo). */
  _pushTempo() {
    this._settingTempo = true;
    try { this.tempoStore.setBpm(this.settings.bpm); } finally { this._settingTempo = false; }
  }
  /** A tempo change from elsewhere (Editor, Looper): the scheduler takes it from the next beat it writes. */
  _onGlobalTempo(bpm) {
    if (this._settingTempo) return;
    this.settings = this.scheduler.setSettings({ bpm });
    this.save(); this.showSettings();
  }
  apply(partial) {
    this.settings = this.scheduler.setSettings(partial);
    this.save(); this.showSettings();
    if (partial.bpm !== undefined) this._pushTempo();
  }
  sinkLabel() { const s = this.q('out'); return s?.selectedOptions?.[0]?.textContent || ''; }
  /** Fill the output list (only where setSinkId exists): the browser default plus every audio output. */
  async refreshDevices() {
    const row = this.q('outrow'), sel = this.q('out');
    if (!row || !sel) return;
    if (!this.sinkSupported || !navigator.mediaDevices?.enumerateDevices) { row.hidden = true; return; }
    row.hidden = false;
    try {
      const all = await navigator.mediaDevices.enumerateDevices();
      const outs = all.filter(d => d.kind === 'audiooutput');
      sel.replaceChildren(new Option('Default output', ''), ...outs.map((d, i) => new Option(d.label || `Output ${i + 1}`, d.deviceId)));
      sel.value = outs.some(d => d.deviceId === this.sinkId) ? this.sinkId : '';
      this.sinkId = sel.value;
      this.scheduler.sinkId = this.sinkId;   // a vanished device falls back to the default here too
      if (GP5.test(this.sinkLabel())) row.title = "The GP-5's USB output: the clicks play through the pedal";
    } catch { row.hidden = true; }
  }
  // ---- the beat dots: one per beat, beat 1 ringed; the scheduler's due beat lights the next one
  renderDots() {
    const box = this.q('dots'), beats = this.settings.beats;
    box.replaceChildren(...Array.from({ length: beats }, (_, i) => el('span', 'mtbeat' + (i === 0 ? ' first' : ''), String(i + 1))));
  }
  showBeat(beat) {
    this.root.querySelectorAll('.mtbeat').forEach((d, i) => d.classList.toggle('on', i === beat));
    const label = this.q('beatlabel');
    const text = beat >= 0 ? `Beat ${beat + 1} of ${this.settings.beats}` : this.scheduler.running ? 'Starting…' : 'Ready';
    if (label.dataset.en !== text) { label.dataset.en = text; label.textContent = text; }   // the translator rewrites these texts
  }
  renderStart() {
    const b = this.q('start'), on = this.scheduler.running;
    b.textContent = on ? 'Stop' : 'Start';
    b.className = 'btn ' + (on ? 'ghost' : 'primary');
    b.setAttribute('aria-pressed', String(on));
  }
  async toggle() {
    if (this.scheduler.running) {
      this.scheduler.stop(); this._stopPump(); this.renderStart(); this.renderLibrary(); this.showBeat(-1); return;
    }
    try {
      const rec = this.selectedLoop();
      if (rec) {
        if (!this.scheduler.ctx) { try { await this.scheduler.ensureContext(); } catch { /* decoded offline below */ } }
        const buffer = await this._bufferFor(rec);
        this.scheduler.setLoop({ buffer, bpm: rec.bpm, mode: this.loopMode, volume: this.loopVolume, clickOn: this.clickOn });
        this.settings = this.scheduler.settings; this._pushTempo(); this.showSettings();
      }
      await this.scheduler.start();
      this.renderStart(); this.renderLibrary(); this._startPump();
    } catch (e) { this.hooks.toast?.(`Could not start the metronome: ${e.message || e}`, 'bad'); }
  }
  _startPump() { if (this.raf == null) this.raf = requestAnimationFrame(() => this._pump()); }
  _stopPump() { if (this.raf != null) cancelAnimationFrame(this.raf); this.raf = null; }
  _pump() {
    this.raf = null;
    if (!this.scheduler.running) return;
    const due = this.scheduler.takeDueBeat();
    if (due) this.showBeat(due.beat);
    this.raf = requestAnimationFrame(() => this._pump());
  }
  /** The controls in step with the settings (a field being typed in is left alone, as on the Looper page). */
  showSettings() {
    const s = this.settings;
    if (document.activeElement !== this.q('bpm')) this.q('bpm').value = s.bpm;
    this.q('bpmbig').textContent = s.bpm;
    this.q('bpmrange').value = s.bpm;
    this.q('beats').value = String(s.beats);
    this.q('accent').checked = s.accent;
    if (document.activeElement !== this.q('volume')) this.q('volume').value = s.volume;
    this.q('volv').textContent = `${Math.round(s.volume * 100)}%`;
    this.showLoopControls();
  }

  // ---- drum loops ----
  selectedLoop() { return this.loops.find(x => x.id === this.selectedLoopId) || null; }
  async _saveLoopIndex() { await idbPut(LOOP_INDEX_KEY, this.loops); }
  /** Loops saved in this browser (name, tempo, length in the index; the bytes under their own key). */
  async loadLoops() {
    try {
      const index = await idbGet(LOOP_INDEX_KEY).catch(() => null);
      this.loops = Array.isArray(index) ? index.filter(x => x && x.id) : [];
    } catch { this.loops = []; }
    if (!this.selectedLoop() && this.loops.length) this.selectedLoopId = this.loops[0].id;
    const sel = this.selectedLoop();
    if (sel?.beatsPerBar && sel.beatsPerBar !== this.settings.beats) { this.apply({ beats: sel.beatsPerBar }); this.renderDots(); }
    this.renderLoops();
    const rec = this.selectedLoop();
    if (rec) this._bufferFor(rec).catch(() => { /* decoded again when Start is pressed */ });
  }
  /** Decode audio bytes, keeping the file's channels (stereo stays stereo): on the scheduler's context when
   *  it exists, else on an offline one (no sound is made, so no output device is involved). */
  async _decode(bytes) {
    let ctx = this.scheduler.ctx;
    if (!ctx && typeof OfflineAudioContext !== 'undefined') ctx = new OfflineAudioContext(2, 1, 44100);
    if (!ctx) ctx = await this.scheduler.ensureContext();
    return ctx.decodeAudioData(bytes.slice(0));   // decodeAudioData detaches what it is given
  }
  async _bufferFor(rec) {
    if (this.loopBuffers.has(rec.id)) return this.loopBuffers.get(rec.id);
    const blob = await idbGet(loopKey(rec.id));
    if (!blob) throw new Error(`The loop "${rec.name}" is no longer in this browser. Add it again.`);
    const buffer = await this._decode(await blob.arrayBuffer());
    if (!rec.duration) { rec.duration = buffer.duration; this._saveLoopIndex().catch(() => {}); }
    this.loopBuffers.set(rec.id, buffer);
    return buffer;
  }
  async addLoopFiles(fileList) {
    const files = [...(fileList || [])].filter(f => f && (/^audio\//.test(f.type || '') || AUDIO_FILE.test(f.name || '')));
    if (!files.length) { this.hooks.toast?.('Those files are not audio loops (WAV or MP3).', 'bad'); return; }
    let added = 0, last = null;
    for (const file of files) {
      try {
        const bytes = await file.arrayBuffer();
        const buffer = await this._decode(bytes);
        const guess = guessLoopBpm(file.name, buffer.duration, 4);
        const rec = {
          id: `${Date.now()}-${Math.random().toString(36).slice(2, 9)}`, name: file.name, bpm: guess.bpm,
          duration: buffer.duration, type: file.type || '', size: file.size, source: guess.source,
        };
        await idbPut(loopKey(rec.id), new Blob([bytes], { type: file.type || 'audio/wav' }));   // the original file bytes, as picked or dropped
        this.loops.push(rec);
        await this._saveLoopIndex();
        this.loopBuffers.set(rec.id, buffer);
        added++; last = rec;
      } catch (err) { this.hooks.toast?.(`Could not read ${file.name}: ${err.message || err}`, 'bad'); }
    }
    if (added && last) {
      this.selectedLoopId = last.id; this.save();
      await this._applySelectedLoop();
      this.renderLoops();
      this.hooks.toast?.(`${added} drum loop${added === 1 ? '' : 's'} added.`, 'ok');
    }
  }
  async selectLoop(id) {
    this.selectedLoopId = id; this.save(); this.renderLoops();
    const rec = this.selectedLoop();
    if (rec?.beatsPerBar && rec.beatsPerBar !== this.settings.beats) { this.apply({ beats: rec.beatsPerBar }); this.renderDots(); this.showBeat(-1); }
    await this._applySelectedLoop();
  }
  async removeLoop(id) {
    const rec = this.loops.find(x => x.id === id);
    this.loops = this.loops.filter(x => x.id !== id);
    this.loopBuffers.delete(id);
    try { await idbDel(loopKey(id)); await this._saveLoopIndex(); } catch { /* the list below is still right */ }
    if (this.selectedLoopId === id) this.selectedLoopId = this.loops[0]?.id || null;
    this.save(); this.renderLoops();
    await this._applySelectedLoop();
    if (rec) this.hooks.toast?.(`Removed "${rec.name}".`);
  }
  // ---- built-in library: the patterns in drum_patterns.js, rendered by the looper's kit ----
  /** Clicking a pattern: add it if needed, then play it in time with the click; clicking the playing one stops. */
  async toggleLibraryPattern(entry, btn) {
    const rec = this.loops.find(x => x.lib === libId(entry));
    if (rec && rec.id === this.selectedLoopId && this.scheduler.running) { await this.toggle(); return; }
    if (!rec) {
      await this.addLibraryPattern(entry, btn);
      if (!this.loops.some(x => x.lib === libId(entry))) { this.renderLibrary(); return; }   // the add failed (toasted there)
    } else {
      this.selectedLoopId = rec.id; this.save();
      if (rec.beatsPerBar && rec.beatsPerBar !== this.settings.beats) { this.apply({ beats: rec.beatsPerBar }); this.renderDots(); this.showBeat(-1); }
      await this._applySelectedLoop();
    }
    if (!this.scheduler.running) await this.toggle();
    this.renderLibrary();
  }
  /** The library rows, grouped by signature; a pattern already added says so instead of offering itself again. */
  renderLibrary() {
    const box = this.q('libgroups'); if (!box) return;
    box.replaceChildren(...['4/4', '3/4'].filter(sig => DRUM_LIBRARY.some(x => x.sig === sig)).map(sig => {
      const wrap = el('div', 'mtlibgroupwrap');
      wrap.append(el('div', 'mtlibgroup', `${sig} patterns`));
      const list = el('ul', 'mtlooplist mtliblist');
      let n = 0;
      for (const entry of DRUM_LIBRARY.filter(x => x.sig === sig)) {
        const rec = this.loops.find(x => x.lib === libId(entry));
        const playing = !!rec && rec.id === this.selectedLoopId && this.scheduler.running;
        const li = el('li', 'mtlibrow' + (rec ? ' added' : '') + (playing ? ' playing' : ''));
        const btn = el('button', 'btn ghost small mtlibadd', playing ? 'Stop' : 'Play');
        btn.type = 'button';
        li.onclick = () => this.toggleLibraryPattern(entry, btn);
        const name = el('span', 'mtloopname', entry.name); name.title = entry.name;
        const check = el('span', 'mtlibcheck' + (rec ? ' on' : '')); check.setAttribute('aria-hidden', 'true');
        li.append(check, el('span', 'mtlibnum', String(++n).padStart(2, '0')), name, el('span', 'mtloopmeta', `${entry.bpm} BPM`), btn);
        list.append(li);
      }
      wrap.append(list);
      return wrap;
    }));
  }
  /** Add one built-in pattern to this browser's loops (rendered as WAV, at its own tempo and signature). */
  async addLibraryPattern(entry, btn) {
    if (btn) { btn.disabled = true; btn.textContent = 'Adding…'; }
    try {
      const rate = 48000, bytes = wavBytes(renderPattern(entry, rate), rate);
      const buffer = await this._decode(bytes);
      const rec = {
        id: `${Date.now()}-${Math.random().toString(36).slice(2, 9)}`, name: entry.name, bpm: entry.bpm,
        duration: buffer.duration, type: 'audio/wav', size: bytes.byteLength, source: 'library',
        lib: libId(entry), beatsPerBar: entry.sig === '3/4' ? 3 : 4,
      };
      await idbPut(loopKey(rec.id), new Blob([bytes], { type: 'audio/wav' }));
      this.loops.push(rec); await this._saveLoopIndex(); this.loopBuffers.set(rec.id, buffer);
      this.selectedLoopId = rec.id; this.save();
      if (rec.beatsPerBar !== this.settings.beats) { this.apply({ beats: rec.beatsPerBar }); this.renderDots(); this.showBeat(-1); }
      await this._applySelectedLoop();
      this.renderLoops();
      this.hooks.toast?.(`"${entry.name}" added.`, 'ok');
    } catch (err) {
      this.hooks.toast?.(`Could not add "${entry.name}": ${err.message || err}`, 'bad');
      this.renderLibrary();
    }
  }
  /** Wire the picked loop into the scheduler (decoded on the scheduler's clock): starting it is Start's job,
   *  but a pick, a correction or a mode change while playing takes hold at the next beat 1. */
  async _applySelectedLoop() {
    const rec = this.selectedLoop();
    try {
      if (!rec) { this.scheduler.setLoop(null); this.renderLoopNote(); return; }
      const buffer = await this._bufferFor(rec);
      if (this.scheduler.loop && this.scheduler.loop.buffer === buffer) {
        this.scheduler.updateLoop({ bpm: rec.bpm, mode: this.loopMode, volume: this.loopVolume, clickOn: this.clickOn });
      } else {
        this.scheduler.setLoop({ buffer, bpm: rec.bpm, mode: this.loopMode, volume: this.loopVolume, clickOn: this.clickOn });
      }
      this.settings = this.scheduler.settings;
      this._pushTempo();              // "follow the loop" just made the loop's tempo the global one
      this.showSettings();
    } catch (err) { this.hooks.toast?.(`Could not play that loop: ${err.message || err}`, 'bad'); }
    this.renderLoopNote();
  }
  setLoopMode(mode) {
    this.loopMode = mode === LOOP_MODE_FOLLOW_BPM ? LOOP_MODE_FOLLOW_BPM : LOOP_MODE_FOLLOW_LOOP;
    this.save(); this.showLoopControls();
    this._applySelectedLoop();
  }
  setClickOn(on) {
    this.clickOn = !!on;
    this.scheduler.setClickOn(this.clickOn);
    this.save(); this.showLoopControls();
  }
  setLoopVolume(value) {
    this.loopVolume = clampVolume(value);
    if (this.scheduler.loop) this.scheduler.updateLoop({ volume: this.loopVolume });
    this.save(); this.showLoopControls();
  }
  showLoopControls() {
    const followLoop = this.q('modefollowloop'), followBpm = this.q('modefollowbpm');
    if (followLoop) followLoop.checked = this.loopMode === LOOP_MODE_FOLLOW_LOOP;
    if (followBpm) followBpm.checked = this.loopMode === LOOP_MODE_FOLLOW_BPM;
    const click = this.q('clickon'); if (click) click.checked = this.clickOn;
    const vol = this.q('loopvolume');
    if (vol && document.activeElement !== vol) vol.value = this.loopVolume;
    const volv = this.q('loopvolv'); if (volv) volv.textContent = `${Math.round(this.loopVolume * 100)}%`;
    const send = this.q('sendpedal'); if (send) send.checked = this.tempoStore.sendToPedal;
    this.renderLoopNote();
  }
  renderLoopNote() {
    const note = this.q('loopnote');
    if (!note) return;
    const rec = this.selectedLoop();
    let text = '';
    if (!rec) text = 'Pick a pattern to play it in time with the click.';
    else if (this.loopMode === LOOP_MODE_FOLLOW_LOOP) text = `Follow the loop: the tempo is this loop's ${rec.bpm} BPM, played at its natural speed.`;
    else {
      const t = effectiveLoopTiming({ mode: this.loopMode, metronomeBpm: this.settings.bpm, loopBpm: rec.bpm, durationSeconds: rec.duration || 0 });
      text = `Follow the BPM: this loop plays at ×${t.rate.toFixed(2)} (metronome ${this.settings.bpm} ÷ loop ${rec.bpm}), so its pitch shifts a little; the rate is limited to 0.75–1.33${t.clamped ? ' and is at that limit now' : ''}.`;
    }
    if (note.dataset.en !== text) { note.dataset.en = text; note.textContent = text; }
  }
  renderLoops() {
    const list = this.q('looplist');
    if (!list) { this.renderLibrary(); return; }   // no loops list any more: the library rows carry the state
    const empty = this.q('loopempty');
    if (empty) empty.hidden = this.loops.length > 0;
    list.replaceChildren(...this.loops.map(rec => {
      const on = rec.id === this.selectedLoopId;
      const li = el('li', 'mtloop' + (on ? ' on' : ''));
      const pick = el('label', 'mtloopselect');
      const radio = el('input'); radio.type = 'radio'; radio.name = 'mtloopselect'; radio.checked = on;
      radio.onchange = () => { if (radio.checked) this.selectLoop(rec.id); };
      pick.append(radio, el('span', 'mtloopname', rec.name));
      pick.querySelector('.mtloopname').title = rec.name;
      const meta = el('span', 'mtloopmeta', rec.duration ? `${rec.duration.toFixed(1)}s` : '');
      const bpmLabel = el('label', 'mtloopbpm');
      const bpmInput = el('input'); bpmInput.type = 'number'; bpmInput.min = '30'; bpmInput.max = '300'; bpmInput.step = '1'; bpmInput.value = rec.bpm;
      bpmInput.setAttribute('aria-label', `Tempo of ${rec.name} in BPM`);
      bpmInput.onchange = async () => {
        rec.bpm = clampLoopBpm(bpmInput.value); bpmInput.value = rec.bpm;
        try { await this._saveLoopIndex(); } catch { /* kept for this visit */ }
        if (rec.id === this.selectedLoopId) await this._applySelectedLoop(); else this.renderLoopNote();
      };
      bpmLabel.append(el('span', 'ctllabel', 'BPM'), bpmInput);
      const remove = el('button', 'btn ghost small mtloopremove', 'Remove');
      remove.type = 'button';
      remove.onclick = () => this.removeLoop(rec.id);
      li.append(pick, meta, bpmLabel, remove);
      return li;
    }));
    this.renderLoopNote();
    this.renderLibrary();
  }
}