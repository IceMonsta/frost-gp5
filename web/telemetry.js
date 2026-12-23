// Anonymous usage report (opt-in): once a week at most, a browser connected to a Frost pedal may send which effects
// its presets use, the pedal's firmware version and this website's version to the project's collector: free public
// counters (no account), a Google Form whose answers fill a Google Sheet, or the Apps Script web app in tools/telemetry/. Nothing is sent unless TELEMETRY_URL is set AND the person said yes; preset
// names, MODEL / CAB files and knob values are never sent. The id is a random number made in this browser, only to
// count people once; it says nothing about who they are.
import { effectUsage, presetBlocks, pickable } from './effect_usage.js?v=1.19.0';

/** The collector's address: a Google Form's .../formResponse URL (with TELEMETRY_FIELD, its question's entry.N), or
 *  an Apps Script web app's .../exec URL (tools/telemetry/Code.gs). Empty: the whole feature stays off. */
export const TELEMETRY_URL = 'https://abacus.jasoncameron.dev/frost-gp5-usage';
export const TELEMETRY_FIELD = '';
export const KEYS = { consent: 'frost.telemetry', id: 'frost.telemetry.id', sent: 'frost.telemetry.sent', counted: 'frost.telemetry.counted' };

/** Public counters (abacus.jasoncameron.dev: free, no account, CORS; 30 requests per 10 s per address): a URL of the
 *  form https://abacus.jasoncameron.dev/<namespace> makes the report a set of counters that each browser adds 1 to at
 *  most once: people, fw-<version>, fx-<effect> (in a preset) and on-<effect> (switched on in a preset). Nothing
 *  else leaves the browser, not even the random id. Anyone can read the counters (stats.html does). */
export const COUNTER = /^(https:\/\/abacus\.jasoncameron\.dev)\/([A-Za-z0-9_.-]{3,48})$/;
/** Firmware versions the stats page looks up; a version not listed is counted as fw-other too. */
export const FIRMWARE_VERSIONS = ['0.1.0', '0.2.0', '0.2.1', '0.3.0', '0.4.0'];
const keyPart = v => String(v || '').replace(/[^A-Za-z0-9_.-]/g, '-').slice(0, 40) || 'unknown';
/** The counter keys one report adds to (each at most once per browser). */
export function counterKeys(report) {
  const fw = keyPart(report.firmware);
  const keys = ['people', 'fw-' + fw];
  if (fw !== 'unknown' && !FIRMWARE_VERSIONS.includes(fw)) keys.push('fw-other');
  for (const [type, , presets, on] of report.fx) { if (presets > 0) keys.push('fx-' + type); if (on > 0) keys.push('on-' + type); }
  return keys;
}
const pause = ms => new Promise(r => setTimeout(r, ms));
/** Add 1 to each counter this browser has not counted yet, slowly (the service allows 30 requests per 10 s). Stops at
 *  the first failure; what was not counted is tried again next time. */
export async function sendCounts(report, { url = TELEMETRY_URL, storage, fetchFn = fetch, now = Date.now(), wait = pause, gap = 400 } = {}) {
  const m = COUNTER.exec(url); if (!m) return false;
  let done; try { done = new Set(JSON.parse(get(storage, KEYS.counted) || '[]')); } catch { done = new Set(); }
  for (const k of counterKeys(report)) {
    if (done.has(k)) continue;
    const r = await fetchFn(`${m[1]}/hit/${m[2]}/${k}`, { method: 'GET', cache: 'no-store' });
    if (!r || !r.ok) throw new Error('counter ' + k + ': ' + (r && r.status));
    done.add(k); put(storage, KEYS.counted, JSON.stringify([...done]));
    await wait(gap);
  }
  put(storage, KEYS.sent, String(now));
  return true;
}
/** Read the counters back: { people, firmware: [[version, people]], effects: [{type, name, presets, on}] } (stats.html). */
export async function readCounts(catalog, { url = TELEMETRY_URL, fetchFn = fetch, wait = pause, gap = 350, progress = () => {} } = {}) {
  const m = COUNTER.exec(url); if (!m) throw new Error('No counter address set.');
  const ids = pickable(catalog);
  const keys = ['people', ...[...FIRMWARE_VERSIONS, 'other', 'unknown'].map(v => 'fw-' + v), ...ids.flatMap(t => ['fx-' + t, 'on-' + t])];
  const n = {};
  for (let i = 0; i < keys.length; i++) {
    let r = await fetchFn(`${m[1]}/get/${m[2]}/${keys[i]}`, { cache: 'no-store' });
    if (r && r.status === 429) { await wait(10000); r = await fetchFn(`${m[1]}/get/${m[2]}/${keys[i]}`, { cache: 'no-store' }); }
    n[keys[i]] = r && r.ok ? Number((await r.json()).value) || 0 : 0;
    progress(i + 1, keys.length);
    await wait(gap);
  }
  return {
    people: n.people,
    firmware: [...FIRMWARE_VERSIONS, 'other', 'unknown'].map(v => [v, n['fw-' + v]]).filter(([, c]) => c > 0).sort((a, b) => b[1] - a[1]),
    effects: ids.map(t => ({ type: t, name: catalog.effects?.[t]?.name || String(t), presets: n['fx-' + t], on: n['on-' + t] })).sort((a, b) => b.presets - a.presets || b.on - a.on),
  };
}
/** The counters as CSV: effect, people with it in a preset, people with it switched on. */
export function countsCsv(c) {
  const q = v => /[",\n]/.test(String(v)) ? '"' + String(v).replace(/"/g, '""') + '"' : String(v);
  return ['effect,people with it in a preset,people with it switched on', ...c.effects.map(e => [q(e.name), e.presets, e.on].join(',')), '',
    'firmware,people', ...c.firmware.map(([v, k]) => [q(v), k].join(',')), '', 'people,' + c.people].join('\n') + '\n';
}
export const EVERY = 7 * 24 * 3600 * 1000;

const get = (s, k) => { try { return s?.getItem(k) ?? null; } catch { return null; } };
const put = (s, k, v) => { try { if (v == null) s?.removeItem(k); else s?.setItem(k, v); } catch { /* private mode: nothing kept */ } };

/** 'on', 'off', or null when the person was not asked yet. */
export function consent(storage) { const v = get(storage, KEYS.consent); return v === 'on' || v === 'off' ? v : null; }
export function setConsent(storage, on) { put(storage, KEYS.consent, on ? 'on' : 'off'); if (!on) put(storage, KEYS.sent, null); }
/** This browser's random id (made on first use). */
export function installId(storage, random = () => crypto.randomUUID()) {
  let id = get(storage, KEYS.id);
  if (!/^[0-9a-f-]{36}$/.test(id || '')) { id = random(); put(storage, KEYS.id, id); }
  return id;
}
/** A report is due when none was sent from this browser in the last week. */
export function due(storage, now = Date.now()) { const t = Number(get(storage, KEYS.sent)); return !(t > 0 && now - t < EVERY && t <= now); }

/** The pedal's firmware version (7E 1E "FROST_FW:0.2.1"), '' when it does not say. */
export async function firmwareVersion(ask) {
  try {
    const r = await ask(new Uint8Array([0x7e, 0x1e]));
    if (!r || r.length < 4 || r[2] !== 1) return '';
    return new TextDecoder().decode(r.subarray(3)).replace(/\0.*$/s, '').replace(/^FROST_FW:/, '').replace(/[^\x20-\x7e]/g, '').slice(0, 32);
  } catch { return ''; }
}

/** The report: { v, id, site, firmware, storage, slots, presets, fx: [[type, name, presets, on], ...] }. */
export function usageReport({ id, site, firmware, storage, slots, catalog, records }) {
  const chains = [];
  for (const [k, r] of Object.entries(records || {})) { try { chains.push(presetBlocks(+k, r)); } catch { /* a damaged record is left out */ } }
  const u = effectUsage(catalog, chains);
  return { v: 1, id, site: String(site || ''), firmware: String(firmware || ''), storage: storage | 0, slots: slots | 0, presets: u.presets, fx: u.effects.map(e => [e.type, e.name, e.presets, e.on]) };
}

/** The report as one line for a Google Form answer, split by "|" into the sheet's columns:
 *  v1|id|website|firmware|storage|slots|presets|effects in presets (;)|effects switched on (;) */
export function reportLine(r) {
  const t = x => String(x).replace(/[|;\r\n]/g, ' ').replace(/[^\x20-\x7e]/g, '').trim();
  return ['v1', r.id, t(r.site), t(r.firmware) || 'unknown', r.storage, r.slots, r.presets, r.fx.map(f => t(f[1])).join(';'), r.fx.filter(f => f[3] > 0).map(f => t(f[1])).join(';')].join('|');
}
/** Send a report (a simple POST, so the browser makes no preflight; the answer cannot be read and is not needed):
 *  to a Google Form as its one answer, else as JSON to the Apps Script collector. */
export async function sendReport(report, { url = TELEMETRY_URL, field = TELEMETRY_FIELD, storage, fetchFn = fetch, now = Date.now() } = {}) {
  if (!url) return false;
  const form = /\/formResponse$/.test(url);
  if (form && !/^entry\.\d+$/.test(field)) return false;
  const body = form ? new URLSearchParams({ [field]: reportLine(report) }).toString() : JSON.stringify(report);
  await fetchFn(url, { method: 'POST', mode: 'no-cors', headers: { 'Content-Type': form ? 'application/x-www-form-urlencoded' : 'text/plain;charset=utf-8' }, body, keepalive: true });
  put(storage, KEYS.sent, String(now));
  return true;
}

export const ASK_TITLE = 'Share anonymous effect usage?';
export const ASK_TEXT = 'Help decide which effects to improve: once a week this website can send which effects your presets use and the firmware version. No preset names, no files, nothing about you; a random number counts each browser once. You can turn it off on Presets → Effect usage.';

/** After connecting a pedal: ask once, then report at most weekly. confirm(title, text, ok) -> Promise<boolean>. */
export async function afterConnect({ storage, confirm, pedalAsk, catalog, records, store, site, url = TELEMETRY_URL, field = TELEMETRY_FIELD, fetchFn = fetch, now = Date.now(), wait = pause }) {
  if (!url || !store || !records) return 'off';
  let c = consent(storage);
  if (c === null) { c = (await confirm(ASK_TITLE, ASK_TEXT, 'Share')) ? 'on' : 'off'; setConsent(storage, c === 'on'); }
  if (c !== 'on' || !due(storage, now)) return c;
  const report = usageReport({ id: installId(storage), site, firmware: await firmwareVersion(pedalAsk), storage: store.layout?.storage, slots: store.slots, catalog, records });
  try { return (await (COUNTER.test(url) ? sendCounts(report, { url, storage, fetchFn, now, wait }) : sendReport(report, { url, field, storage, fetchFn, now }))) ? 'sent' : 'off'; } catch { return 'failed'; }
}
