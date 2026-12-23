// The pedals of the Color skins (web/color.js): every effect has a face whose controls stay on the enclosure and do not
// overlap each other, a pictogram, and every picture it asks for exists (also for Skin · Color Dark).
import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
const web = new URL('../../web/', import.meta.url);
const { isGraphicEq } = await import('../../web/gear.js?v=1.19.0');
const { effects, colors } = JSON.parse(readFileSync(new URL('effects.json', web), 'utf8'));
const pictures = new Set();
const C = await import('../../web/color.js?v=1.19.0'), { ICONS } = await import('../../web/color_icons.js?v=1.19.0');
for (const [t, eff] of Object.entries(effects)) {
  const lay = C.colorLayout(eff, isGraphicEq(eff)), F = C.colorFace(lay), name = `color ${t} ${eff.short} (${lay.size})`;
  assert.ok(ICONS[eff.short], `${name}: no pictogram`);
  const all = [...lay.knobs, ...lay.toggles, ...(lay.selectors ?? []), ...lay.rest, ...lay.sliders, ...(lay.pick >= 0 ? [lay.pick] : [])];   // selectors: the levers of a multi-way choice; pick: a long list on the screen (CLEARCOAT's rooms)
  assert.equal(new Set(all).size, all.length, name); assert.equal(all.length, eff.params.length - (eff.short === 'NAM' ? 1 : 0), name);
  if (eff.short !== 'IR') {
    // wide pedals without a screen: the LED sits beside the footswitch (checked below), and the knobs are checked by their rings of dots;
    // a pedal with a screen (the delays, the NAM capture) keeps the screen pedals' aligned columns and is checked like them
    const wide = lay.size === 'W' && !lay.model && lay.display < 0;
    const c = [...(wide ? [] : F.knobs.map(k => [k.x, k.y, k.k / 1.044 * 0.75])), ...F.switches.map(s => [s.x, s.y, 4.5]), [F.icon.x, F.icon.y, F.icon.k / 2], ...(wide || F.led.y > 80 ? [] : [[F.led.x, F.led.y, 1.5]])];
    c.forEach(([x, y, r], i) => {
      const floor = Math.min(...F.feet.map(f => f.y - f.k / 2)) + 0.01;   // the jacks are no longer drawn: nothing may reach into the footswitch
      assert.ok(x - r >= 0 && x + r <= F.W && y - r >= 0 && y + r <= floor, `${name}: control ${i} leaves the face`);
      c.slice(i + 1).forEach(([x2, y2, r2]) => assert.ok(Math.hypot(x - x2, y - y2) >= r + r2 - 1, `${name}: controls overlap`));
    });
  }
  if (lay.size === 'W' && !lay.model && lay.display < 0) {
    const foot = F.feet[0], R = k => k.k / 1.044, ring = k => C.ringDots(k), dist = (p, q) => Math.hypot(p[0] - q[0], p[1] - q[1]);
    assert.ok(Math.abs(foot.x - F.W / 2) < 0.3, `${name}: the footswitch is not in the middle`);
    assert.ok(Math.abs(F.led.y - foot.y) < 0.01 && F.led.x - foot.x > 12 && F.led.x + 2 < F.W - 14, `${name}: the LED is not beside the footswitch`);   // 14 mm: the 9VDC print starts at 85.8 mm
    F.knobs.forEach((k, i) => {
      assert.ok(k.k / 1.044 >= 14, `${name}: knob too small`);
      assert.ok(k.x - R(k) * 0.72 >= 4 && k.x + R(k) * 0.72 <= F.W - 4, `${name}: knob ${i} leaves the face (sideways)`);
      const above = k.up ? k.y - R(k) * 0.72 - 3.9 : k.y - R(k) * 0.72, below = k.up ? k.y + R(k) * 0.72 : k.y + R(k) * 0.72 + 3.9;
      assert.ok(above >= 5 && below <= 58.5 && below < F.icon.y - F.icon.k / 2 - 6, `${name}: knob ${i} leaves the face (vertically)`);
      F.knobs.slice(i + 1).forEach(o => {
        const pts = [...ring(k), [k.x, k.y]], qts = [...ring(o), [o.x, o.y]];
        for (const p of ring(k)) { assert.ok(dist(p, [o.x, o.y]) >= R(o) / 2 + 1.5, `${name}: a dot touches another knob`); for (const q of ring(o)) assert.ok(dist(p, q) >= 1.4, `${name}: rings overlap`); }
        for (const q of ring(o)) assert.ok(dist(q, [k.x, k.y]) >= R(k) / 2 + 1.5, `${name}: a dot touches another knob`);
        assert.ok(dist([k.x, k.y], [o.x, o.y]) >= R(k) / 2 + R(o) / 2 + 2, `${name}: knobs overlap`);
      });
      F.switches.forEach(s => assert.ok(!(Math.abs(s.x - k.x) < R(k) * 0.72 + 4.5 && k.y + R(k) * 0.72 + 3.9 > s.y - 9), `${name}: a switch touches a knob name`));
    });
  }
  for (const m of C.colorPedal(eff, colors[eff.category], true, false, lay).matchAll(/href="([^"?]+)\?/g)) pictures.add(m[1]);
}
for (const m of C.colorKnobHtml().matchAll(/src="([^"?]+)\?/g)) pictures.add(m[1]);
// Skin · Color Dark (data-palette="dark"): its own enclosure pictures (gear/color/dark), its paint, white ink on every pedal.
globalThis.document = { documentElement: { dataset: { gear: 'color', palette: 'dark' } } };
assert.equal(C.PAINT_DARK.length, C.PAINT_LIGHT.length, 'dark paint: one colour per category');
assert.equal(new Set(C.PAINT_DARK).size, C.PAINT_DARK.length, 'dark paint: every category has its own colour');
assert.deepEqual(C.paint(), C.PAINT_DARK); assert.equal(C.effectColor({ colors }, 5), '#3F6F96');
for (let cat = 0; cat < 9; cat++) assert.equal(C.inkOf(cat), '#fff', `dark ink ${cat}`);
for (const [t, eff] of Object.entries(effects)) {
  const lay = C.colorLayout(eff, isGraphicEq(eff)), svg = C.colorPedal(eff, colors[eff.category], true, false, lay);
  assert.ok(/gear\/color\/dark\/box[ws]?-\d/.test(svg), `dark ${t}: the enclosure comes from gear/color/dark`);
  for (const m of svg.matchAll(/href="([^"?]+)\?/g)) pictures.add(m[1]);
}
for (let cat = 0; cat < 9; cat++) for (const n of ['box', 'boxw', 'boxs']) pictures.add(`gear/color/dark/${n}-${cat}.webp`);
assert.ok(C.colorEmpty().includes('#262A33'), 'dark empty slot');
delete globalThis.document;
for (const p of pictures) assert.ok(existsSync(new URL(p, web)), `missing picture ${p}`);
console.log('color gear ok', pictures.size, 'pictures');
