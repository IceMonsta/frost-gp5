// index.html?demo: a simulated pedal for the live effects editor (7E 14..18,
// same replies as firmware/controller/live_host.h), to try the page without
// hardware. Nothing here talks to a real pedal.
import { buildPresetRecord, readPresetRecord } from './demo_store.js?v=1.19.0';
import { pairOrder, ringAdmits } from './dsp_cost.js?v=1.19.0';

// A nine-slot pedal: six effects, then three empty blocks. store (optional, a demo_store.js DemoStore): the presets
// 7E 1C / 1D / 20 recall and save, all in memory. Six-slot records load with blocks 7 to 9 empty.
export function simulatedPedal(catalog, store = null) {
  const N = 9, native = catalog.rate === 48000, hasCab = t => t === 3 || (native && t === 33);   // the 48 kHz firmware: a NAM may still have a cab of its own
  const types = [34, 13, 33, 3, 22, 19, 255, 255, 255], order = [...Array(N).keys()], enabled = [1, 1, 1, 1, 0, 1, 0, 0, 0];
  const values = types.map(t => (catalog.effects[t]?.params || []).map(p => p.initial));
  const cabs=types.map(()=>0);
  let revision = 1, current = store ? 0 : 255;
  // Like the GP-5: right after a block is replaced it reports not-ready and refuses parameter and switch writes for a
  // moment (measured about 100-300 ms); here, for the next two asks.
  let rebuilding = 0, ctl = 0;   // ctl: the preset's CTL group (7E 23)
  let refusals = 0;   // like the pedal's MEMORY IN USE: a route the delay memory cannot hold is refused (code 0 in 7E 18)
  const apply = rec => {
    const p = readPresetRecord(rec), n = p.types.length, pad = (a, x) => [...a, ...Array(N - n).fill(x)];
    ctl = 0; types.splice(0, N, ...pad(p.types, 255)); enabled.splice(0, N, ...pad(p.enabled, 0)); cabs.splice(0, N, ...pad(p.cabs, 0));
    order.splice(0, N, ...p.order.filter(x => x < N), ...[...Array(N).keys()].slice(n));
    values.splice(0, N, ...types.map((t, s) => (catalog.effects[t]?.params || []).map((q, k) => p.values[s]?.[k] ?? q.initial)));
    revision++;
  };
  if (store?.has(0)) apply(store.record(0));
  return {
    async ask(q) {
      await new Promise(r => setTimeout(r, 15));
      const [, op, s, a, lo, hi] = q, ok = s < N;
      const busy = rebuilding > 0; if (busy) rebuilding--;
      if (op === 0x18) return Uint8Array.from([0x7e, 0x18, busy ? 0 : 1, ...types, ...order, ...enabled, revision & 255, (revision >> 8) & 255, 0, 0, 1, refusals & 255, 0]);   // no DSP LIMIT or CHAIN TOO BIG in the demo
      if (op === 0x14) {
        const v = values[s] || [], out = [0x7e, 0x14, busy ? 0 : 1, s, types[s], enabled[s], order.indexOf(s), v.length];
        for (let i = 0; i < Math.max(8, v.length); i++) { const x = v[i] ?? 0; out.push(x & 255, (x >> 8) & 255); }
        return Uint8Array.from(out);
      }
      if(op===0x19 && ok && hasCab(types[s])){const nam=types[s]===33;const out=[0x7e,0x19,1,s,cabs[s],0,0,cabs[s]<(nam?2:1)?1:0];const name=new TextEncoder().encode(nam && cabs[s]===0?'NONE':cabs[s]>(nam?1:0)?'EMPTY':nam?'BUILT-IN':'BUILT IN');for(let i=0;i<16;i++)out.push(name[i]||0);out.push(0);return Uint8Array.from(out);}
      if(op===0x19)return Uint8Array.from([0x7e,0x19,0]);
      if(op===0x1a){const accepted=ok && hasCab(types[s]) && Number.isInteger(a) && a>=0 && a<=(types[s]!==33?42:cabs[s]?1:0);if(accepted)cabs[s]=a;return Uint8Array.from([0x7e,op,accepted?1:0]);}
      if ((op === 0x15 || op === 0x16) && ok && busy) return Uint8Array.from([0x7e, op, 0]);
      if (op === 0x15 && ok) { const p = catalog.effects[types[s]]?.params[a]; if (p) { let x = (lo | (hi << 8)) << 16 >> 16; values[s][a] = Math.max(p.min, Math.min(p.max, x)); } return Uint8Array.from([0x7e, 0x15, p ? 1 : 0]); }
      if (op === 0x23) { if (q.length >= 4) { ctl = (q[2] | (q[3] << 8)) & ((1 << N) - 1); return Uint8Array.from([0x7e, 0x23, 1]); } return Uint8Array.from([0x7e, 0x23, 1, ctl & 255, ctl >> 8]); }
      if (op === 0x16 && ok) { enabled[s] = a ? 1 : 0; return Uint8Array.from([0x7e, 0x16, 1]); }
      if (op === 0x1f && q.length === 2 + N) { const o = [...q.slice(2)], good = [...o].sort((x, y) => x - y).join() === [...Array(N).keys()].join(); if (good) { order.splice(0, N, ...pairOrder(catalog, types, o)); revision++; } return Uint8Array.from([0x7e, 0x1f, good ? 1 : 0]); }
      if (op === 0x1c && store) return Uint8Array.from([0x7e, 0x1c, 1, current, 255, 0, 0, 0, 100, 1]);   // idle, ready
      if (op === 0x1d && store) { const rec = s >= 0 && s < 60 ? store.has(s) ? store.record(s) : buildPresetRecord('', { types: Array(N).fill(255), enabled: Array(N).fill(0), values: Array(N).fill([]), order: [...Array(N).keys()], cabs: Array(N).fill(0) }) : null;   // an empty place: an empty chain
        if (rec) { apply(rec); current = s; } return Uint8Array.from([0x7e, 0x1d, rec ? 1 : 0]); }
      if (op === 0x20 && store && q.length > 2) {   // save: the live sound becomes preset s, in memory
        const name = new TextDecoder().decode(Uint8Array.from(q.slice(3))).replace(/\u0000.*$/s, '');
        if (!(s >= 0 && s < 60)) return Uint8Array.from([0x7e, 0x20, 0]);
        store.put(s, buildPresetRecord(name, { types, enabled, values, order, cabs })); current = s;
        return Uint8Array.from([0x7e, 0x20, 1]);
      }
      if (op === 0x20) return q.length === 2 ? Uint8Array.from([0x7e, 0x20, 1, 0, 0, 255, 0, 0]) : Uint8Array.from([0x7e, 0x20, 0]);   // the demo cannot save
      if (op === 0x17 && ok && native && hasCab(a) && types.some((t, i) => i !== s && t === a)) return Uint8Array.from([0x7e, 0x17, 0]);   // one NAM and one IR
      if (op === 0x17 && ok && !ringAdmits(catalog, types.map((t, i) => i === s ? a : t))) { refusals++; return Uint8Array.from([0x7e, 0x17, 0]); }   // refused at once, as live_host.h / editor_queue_route
      if (op === 0x17 && ok) { types[s] = a; cabs[s] = 0; { const nam = types.indexOf(33); if (a === 3 && nam >= 0 && cabs[nam]) { cabs[nam] = 0; } } order.splice(0, N, ...pairOrder(catalog, types, order)); ctl &= ~(1 << s); values[s] = (catalog.effects[a]?.params || []).map(p => p.initial); enabled[s] = a === 255 ? 0 : 1; revision++; rebuilding = 2; return Uint8Array.from([0x7e, 0x17, 1]); }
      return null;
    },
  };
}
