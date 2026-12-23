// The stats page: reads the public usage counters (telemetry.js) and shows people, firmware versions and effects.
import { TELEMETRY_URL, COUNTER, readCounts, countsCsv } from './telemetry.js?v=1.19.0';

const $ = id => document.getElementById(id), status = $('status'), out = $('out');
let counts = null;

function el(tag, text, cls) { const e = document.createElement(tag); if (text != null) e.textContent = text; if (cls) e.className = cls; return e; }
function table(head, rows, max) {
  const t = el('table'), h = t.insertRow();
  head.forEach((x, i) => h.appendChild(el('th', x, i ? 'n' : ''))); if (max) h.appendChild(el('th'));
  for (const r of rows) {
    const tr = t.insertRow();
    r.forEach((x, i) => { const c = tr.insertCell(); c.textContent = String(x); if (i) c.className = 'n'; });
    if (max) { const c = tr.insertCell(), b = el('div', null, 'bar'); b.style.width = (100 * r[1] / max) + '%'; c.style.width = '30%'; c.appendChild(b); }
  }
  return t;
}
function render(c) {
  out.replaceChildren(el('h2', 'People'), el('p', String(c.people), 'big'),
    el('h2', 'Firmware'), c.firmware.length ? table(['Version', 'People'], c.firmware) : el('p', 'No reports yet.', 'muted'),
    el('h2', 'Effects in presets'),
    table(['Effect', 'In a preset', 'Switched on'], c.effects.filter(e => e.presets > 0).map(e => [e.name, e.presets, e.on]), Math.max(1, ...c.effects.map(e => e.presets))),
    el('h2', 'In nobody\'s presets'), el('p', c.effects.filter(e => !e.presets).map(e => e.name).join(', ') || 'None.', 'muted'));
}

if (!COUNTER.test(TELEMETRY_URL)) { status.textContent = 'The counters are not set up on this website.'; $('load').disabled = true; }
$('load').onclick = async () => {
  $('load').disabled = true; status.textContent = 'Loading…';
  try {
    const catalog = await (await fetch('effects.json?v=1.19.0')).json();
    counts = await readCounts(catalog, { progress: (i, n) => { status.textContent = `Loading… ${Math.round(100 * i / n)}%`; } });
    render(counts); status.textContent = ''; $('csv').hidden = false;
  } catch (e) { status.textContent = 'Could not load the counts: ' + e.message; }
  $('load').disabled = false;
};
$('csv').onclick = () => {
  const a = el('a'); a.href = URL.createObjectURL(new Blob([countsCsv(counts)], { type: 'text/csv' })); a.download = 'frost-effect-usage.csv'; a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
};
