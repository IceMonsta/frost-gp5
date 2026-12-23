// Drives headless Chrome over the DevTools protocol for tools/doc_web_screens.py: opens the site from that script's
// server, connects it to the simulated pedal through a stand-in Web MIDI port, and saves website-*.webp.
// argv: devtools http origin, site origin, output folder.
import fs from 'node:fs';
import path from 'node:path';

const [, , devtools, site, out] = process.argv;
const sleep = ms => new Promise(r => setTimeout(r, ms));

// The stand-in Web MIDI: one GP-5 port pair; each request goes to the script's server (POST /q), the reply comes
// back as a MIDI message, framed like the pedal's (web/pedal.js buildSysex / parseSysex).
const MIDI = `(() => {
  localStorage.setItem('frost.telemetry', 'off');   // no usage question over the page, and nothing sent
  const listeners = new Set();
  const inp = { id: 'in', name: 'GP-5 Open FW', state: 'connected', onmidimessage: null,
    addEventListener: (t, f) => listeners.add(f), removeEventListener: (t, f) => listeners.delete(f) };
  const deliver = data => { const e = { data }; inp.onmidimessage?.(e); for (const f of listeners) f(e); };
  let line = Promise.resolve();   // one request at a time, replies in order, like the cable
  const out = { id: 'out', name: 'GP-5 Open FW', state: 'connected', send: bytes => { line = line.then(async () => {
    const { parseSysex, buildSysex } = await import('/web/pedal.js');
    const q = parseSysex(Uint8Array.from(bytes)); if (!q) return;
    const hex = [...q].map(b => b.toString(16).padStart(2, '0')).join('');
    const { r } = await (await fetch('/q', { method: 'POST', body: hex })).json();
    if (r != null) deliver(buildSysex(Uint8Array.from(r.match(/../g) || [], h => parseInt(h, 16))));
  }).catch(() => {}); } };
  const access = { inputs: new Map([['in', inp]]), outputs: new Map([['out', out]]), onstatechange: null };
  navigator.requestMIDIAccess = async () => access;
  const query = navigator.permissions.query.bind(navigator.permissions);
  navigator.permissions.query = async d => d && d.name === 'midi' ? { state: 'granted' } : query(d);
})();`;

const ver = await (await fetch(devtools + '/json/version')).json();
const ws = new WebSocket(ver.webSocketDebuggerUrl);
await new Promise((res, rej) => { ws.onopen = res; ws.onerror = rej; });
let next = 0; const pending = new Map();
ws.onmessage = e => { const m = JSON.parse(e.data); const p = m.id && pending.get(m.id); if (!p) return; pending.delete(m.id); m.error ? p.rej(new Error(m.error.message)) : p.res(m.result); };
const send = (method, params = {}, sessionId) => new Promise((res, rej) => { const id = ++next; pending.set(id, { res, rej }); ws.send(JSON.stringify({ id, method, params, sessionId })); });

async function open({ midi, width, height, hash = '' }) {
  const { browserContextId } = await send('Target.createBrowserContext');
  const { targetId } = await send('Target.createTarget', { url: 'about:blank', browserContextId });
  const { sessionId } = await send('Target.attachToTarget', { targetId, flatten: true });
  const s = (m, p) => send(m, p, sessionId);
  await s('Page.enable'); await s('Runtime.enable');
  await s('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: 1, mobile: false });
  if (midi) await s('Page.addScriptToEvaluateOnNewDocument', { source: MIDI });
  await s('Page.navigate', { url: site + '/web/index.html' + hash });
  const page = {
    s,
    async eval(expr) {
      const r = await s('Runtime.evaluate', { expression: expr, awaitPromise: true, returnByValue: true });
      if (r.exceptionDetails) throw new Error(expr + ': ' + (r.exceptionDetails.exception?.description || r.exceptionDetails.text));
      return r.result.value;
    },
    async until(expr, what = expr, ms = 20000) {
      const end = Date.now() + ms;
      while (Date.now() < end) { try { if (await page.eval(`!!(${expr})`)) return; } catch { /* page still loading */ } await sleep(100); }
      throw new Error('timed out waiting for ' + what);
    },
    async click(expr) { await page.eval(`(${expr}).click()`); },
    async shot(name, clip) {
      await page.eval('document.fonts.ready.then(() => true)'); await sleep(400);
      const r = await s('Page.captureScreenshot', { format: 'webp', quality: 90, ...(clip ? { clip: { ...clip, scale: 1 }, captureBeyondViewport: true } : {}) });
      fs.writeFileSync(path.join(out, `website-${name}.webp`), Buffer.from(r.data, 'base64')); console.log('wrote website-' + name + '.webp');
    },
    async close() { await send('Target.closeTarget', { targetId }); await send('Target.disposeBrowserContext', { browserContextId }); },
  };
  await page.until('document.readyState === "complete"', 'the page');
  return page;
}
const byText = (sel, text) => `[...document.querySelectorAll(${JSON.stringify(sel)})].find(e => e.offsetParent && e.textContent.trim() === ${JSON.stringify(text)})`;
const visible = id => `(e => e && !e.hidden && e.offsetParent)(document.getElementById(${JSON.stringify(id)}))`;

// 1. First visit, nothing detected: install first, connect as the second action.
{
  const p = await open({ midi: false, width: 1280, height: 800, hash: '#live' });
  await p.until(visible('live-empty'), 'the welcome screen');
  await p.shot('connect'); await p.close();
}
// 2. A pedal running Frost is plugged in (permission already given): Connect GP-5 becomes the main action.
{
  const p = await open({ midi: true, width: 1280, height: 720, hash: '#live' });
  await p.until('document.getElementById("onboarding-title").textContent === "Frost detected on your GP-5"', 'Frost detected');
  await p.shot('frost-detected'); await p.close();
}
// 3-7. Connected: the Editor with the NAM block selected, the library, Rename, the cabinets, the Presets page.
{
  const p = await open({ midi: true, width: 1600, height: 1000, hash: '#live' });
  await p.until(visible('connect') + ' && !document.getElementById("connect").disabled', 'Connect GP-5');
  await p.click('document.getElementById("connect")');
  await p.until(visible('live-panel'), 'the Editor');
  await p.until('[...document.querySelectorAll("[aria-label^=\'Block 3:\']")].length', 'the chain');
  await p.click('document.querySelector("[aria-label^=\'Block 3:\']")');
  await sleep(5000);   // the "Connected" notice fades
  await p.shot('live-editor');
  await p.eval('location.hash = "#models"');
  await p.until('document.body.innerText.includes("BRITISH CRUNCH")', 'the captures');
  await sleep(800);
  await p.shot('nams-irs');
  await p.click('document.querySelector("[aria-label=\'Rename capture 01\']")');
  await p.until('document.getElementById("confirm").open', 'the Rename window');
  await sleep(500);
  const box = await p.eval('(r => ({ x: Math.floor(r.x) - 20, y: Math.floor(r.y) - 20, width: Math.ceil(r.width) + 40, height: Math.ceil(r.height) + 40 }))(document.getElementById("confirm").getBoundingClientRect())');
  await p.shot('rename', box);
  await p.eval('document.getElementById("confirm").close()');
  await p.until(byText('button', 'Cabinet IRs'), 'the cabinet tab');
  await p.click(byText('button', 'Cabinet IRs'));
  await p.until('document.body.innerText.includes("GREENBACK 412")', 'the cabinets');
  await sleep(800);
  await p.shot('cabinet-library');
  await p.eval('location.hash = "#presets"');
  await p.until('document.querySelector("#preset-list tr[data-i=\'0\']")', 'the preset list');
  await p.click('document.querySelector("#preset-list tr[data-i=\'0\']")');
  await p.until('document.querySelector("#lib-detail .libdchain li .fx")', 'the preset chain');
  await sleep(800);
  const bottom = await p.eval('Math.ceil(document.getElementById("lib-detail").getBoundingClientRect().bottom) + 6');
  await p.shot('presets', { x: 0, y: 0, width: 1600, height: bottom });   // the page scrolls a little: down to the end of its panels
  await p.close();
}
// 8. The Firmware page of a source copy (no bundled firmware: the file-based installation path).
{
  const p = await open({ midi: false, width: 1280, height: 1170, hash: '#firmware' });
  await p.until('document.body.innerText.includes("Firmware")', 'the Firmware page');
  await sleep(500);
  await p.shot('firmware'); await p.close();
}
ws.close();
