// Frost web: what each effect does and the real pedals or plugins it resembles, for the effect info panel
// (the "i" buttons in the effects lists and the description in the selected block's panel).
//
// INFO[type] = [what it does, [references]]. The type is the firmware's effect ID (engine/metadata.h, the
// keys of effects.json). The text is English, as the rest of the page; lang/*.js may translate it (the exact
// sentence is the key). References are only what the sound or the idea resembles, named so a player can look
// them up: no affiliation, and Frost's models are its own DSP (see NOTE). When unsure, an effect has none.
// tests/js/effect_info.mjs checks that every effect in effects.json has an entry.

import { controlNotes, tipFor } from './effect_controls.js?v=1.18.19';

export const NOTE = 'References are for comparison only. Product and company names are trademarks of their owners; Frost is not affiliated with or endorsed by them, and its models are its own DSP, not exact copies.';
export const LIKE = 'Similar to / inspired by';

export const INFO = {
  // UTILITY / CAB
  0: ['A clean volume boost or cut, from -24 to +24 dB; BRIGHT adds a gentle treble lift. Use it to push a drive or amp, or to match preset levels.', ['MXR M133 Micro Amp']],
  1: ['A simple noise gate: it mutes the hiss and hum between notes when the signal falls under THRESH.', []],
  2: ['A three-band tone control (BASS, MID, TREBLE) for quick shaping anywhere in the chain.', []],
  3: ['A speaker cabinet simulation from an impulse response (IR), with low and high cut. Put it after an amp block.', ['Two Notes Torpedo C.A.B. M']],
  4: ['A basic, all-round overdrive: GAIN for the dirt, TONE for the brightness, VOL for the level.', []],
  5: ['A plain mono digital delay with TIME, REPEAT and MIX.', []],
  6: ['A simple mono chorus that thickens the sound with a slowly moving pitch.', []],
  7: ['A simple mono flanger, the swooshing jet sweep; RESO adds resonance.', []],
  8: ['A basic mono reverb with DECAY, TONE and MIX; QUALITY STD is lighter on the DSP.', []],
  // OVERDRIVE
  9: ['The classic mid-hump overdrive: tight lows, a pushed midrange, smooth clipping. Great into an amp for leads.', ['Ibanez Tube Screamer TS808 / TS9']],
  10: ['A dynamic, amp-like blues overdrive with a wide gain range, clean to crunchy, that follows your picking.', ['Boss BD-2 Blues Driver']],
  11: ['A transparent overdrive and clean boost that keeps your clean tone under the drive, with a treble control.', ['Klon Centaur', 'Electro-Harmonix Soul Food']],
  12: ['A British, amp-in-a-box breakup drive with three modes: OD, BOOST and DIST.', ['Marshall Bluesbreaker pedal', 'Analog Man King of Tone / Duke of Tone']],
  13: ['A punchy overdrive that goes from light crunch to a near-distortion; PEAK switches between a smoother LP and a brighter, looser HP voice.', ['Fulltone OCD']],
  40: ['A treble booster: it pushes the upper mids into the amp for classic 60s and 70s British rock leads.', ['Dallas Rangemaster']],
  57: ['A clean boost with a bright switch (older presets; GAIN BOOST replaces it).', ['MXR M133 Micro Amp']],
  62: ['A screamer-style mid drive with more gain and asymmetric clipping, a little brighter and tighter.', ['Boss SD-1 Super Overdrive']],
  69: ['Tape machine saturation without echo: warm compression, even harmonics and the low-end bump of tape. Good on clean or crunch tones.', ['Studer A800-style tape machines', 'Softube Tape']],
  88: ['A transparent overdrive that blends your clean guitar with a soft-clipped copy, so the clean part never goes away; MODE picks the clipping voice.', ['Paul Cochrane Timmy', 'Vemuram Jan Ray (RAY mode)']],
  100: ['A four-band bass overdrive: each band is driven on its own and summed into a final clip, in the spirit of a SansAmp-style bass preamp.', ['Airwindows BassDrive', 'Tech 21 SansAmp Bass Driver DI']],
  // DISTORTION
  14: ['The classic orange box distortion: bright, aggressive and cutting, for rock and punk.', ['Boss DS-1']],
  15: ['A gritty op-amp distortion that goes from crunch to fuzz, with a FILTER control and three clipping types.', ['ProCo RAT']],
  16: ['A simple, raw distortion with only DIST and OUTPUT, edgy and bright.', ['MXR Distortion+']],
  43: ['A round, warm vintage fuzz that cleans up with the guitar volume; BIAS goes from smooth to sputtery.', ['Dallas Arbiter Fuzz Face']],
  54: ['A bit crusher: fewer BITS and a lower sample RATE turn the sound into lo-fi, digital grit.', ['D16 Decimort']],
  56: ['A thick, sustaining fuzz with two clipping stages; TONE in the middle scoops the mids for a huge wall of sound.', ['Electro-Harmonix Big Muff Pi']],
  63: ['A high-gain metal distortion with a powerful active EQ, including a sweepable MIDDLE band.', ['Boss MT-2 Metal Zone']],
  64: ['A hard-clipped distortion with a "color mix" EQ; LOW and HIGH both at 100 give the Swedish death metal chainsaw.', ['Boss HM-2 Heavy Metal']],
  65: ['A versatile fuzz with three modes: a clean-ish BOOST, a classic fuzz (I) and a high-gain, scooped fuzz (II).', ['Boss FZ-2 Hyper Fuzz']],
  76: ['Three plain clippers in one block: soft (TANH), hard (CLIP) and a tight, compressed HEAVY, all anti-aliased.', []],
  81: ['An octave-up fuzz: the wave is folded to double its pitch and pushed into a fuzz. Best on single notes high on the neck.', ['Roger Mayer Octavia', 'Fulltone Octafuzz']],
  94: ['A wavefolder: past the threshold the wave folds back on itself instead of clipping, adding shifting, synth-like overtones.', ['Airwindows Fracture2', 'Buchla-style West Coast wavefolders']],
  // DELAY
  17: ['A clean digital delay up to 800 ms, with a HOLD function for looping a phrase.', ['Boss DD-3']],
  18: ['A warm analog bucket-brigade delay: dark repeats that wobble slightly, up to 300 ms.', ['Boss DM-2']],
  42: ['A tape echo with wow, flutter, age (darker repeats) and tape drive: warm, unstable repeats.', ['Roland RE-201 Space Echo', 'Maestro Echoplex EP-3']],
  60: ['A stereo delay whose echoes bounce between left and right; WIDTH sets the spread.', []],
  80: ['Two independent delays side by side, each with its own time and feedback; in stereo A plays left and B right.', ['Valeton GP-200 Dual Echo']],
  96: ['An echo whose repeats come back pitch-shifted (up to an octave up or down, or reversed), through a filter in the repeats.', ['Airwindows PitchDelay']],
  109: ['A short slapback echo, the quick repeat of a 1950s tape machine; it shares the delay memory with SHIMMER and the reverbs that leave room, so it can follow them.', []],
  110: ['A resonant filter that jumps through a pattern of steps in time with tap tempo, for rhythmic synth-style sweeps.', ['Moog MuRF']],
  111: ['A guitar synth: the note you play drives a square, saw, pulse, sine or triangle oscillator through a resonant filter that opens with your picking.', ['Electro-Harmonix Micro Synthesizer', 'Boss SY-1']],
  112: ['A pitch shifter on a pedal: from the heel (no shift) to the toe it bends the guitar up to the interval you choose, from two octaves up to a dive.', ['DigiTech Whammy']],
  113: ['A granular delay: it plays back small pieces of what you just played, from about TIME ago, at half or double speed or reversed, and can pile them up into a cloud.', ['Red Panda Particle', 'Chase Bliss Mood']],
  114: ['A synth pad: like FREEZE it holds what you play as a sustained pad, but it can make a new pad from every note by itself and sweep it with a resonant filter.', ['Electro-Harmonix Superego', 'Boss SY-1 pad sounds']],
  115: ['A harmonizer: it follows the single notes you play and adds a second voice that stays in the key and scale you set, a third, fifth or sixth above, an octave up, a third below or an octave down.', ['Boss HR-2', 'DigiTech Harmony Man']],
  // REVERB
  19: ['A versatile reverb with four modes: ROOM, HALL, PLATE and a modulated MOD.', ['Boss RV-6']],
  20: ['A drippy surf spring reverb from a tube reverb tank; DWELL drives the tank.', ['Fender 6G15 reverb unit']],
  68: ['A reverb whose tail climbs an octave each time round and blooms into a high, glassy pad; CLOUD gives a soft, drifting wash instead.', ['Strymon BigSky (Shimmer / Cloud)', 'Valhalla Shimmer']],
  70: ['Freezes a moment of your guitar and holds it as a smooth, endless pad while you keep playing over it.', ['Electro-Harmonix Freeze']],
  71: ['A reverse reverb: each note returns as a wash that swells up and stops dead, the dream-pop and shoegaze sound.', []],
  72: ['A dark, warm reverb on a worn tape, with wow, flutter, saturation and hiss in the tail.', ['Chase Bliss Generation Loss (tape wear)']],
  73: ['A lush, smooth studio reverb with SIZE and DECAY for rooms to big halls.', ['Airwindows Verbity2']],
  74: ['A hall reverb that ducks while you play and blooms in the pauses, so a long tail never washes over the notes.', []],
  75: ['A very dense, short studio room with 17 room sizes, from a small room to a large hall.', ['Airwindows ClearCoat']],
  // MODULATION
  21: ['A classic four-stage phaser with a warm, swirling sweep; VOICE picks the smoother SCRIPT or the more intense BLOCK version.', ['MXR Phase 90']],
  22: ['A warm analog bucket-brigade chorus: lush and wide but never cold.', ['Boss CE-2']],
  23: ['A flanger that can also act as a chorus, with a FILTER MATRIX mode that freezes the sweep.', ['Electro-Harmonix Electric Mistress']],
  24: ['An intense jet flanger with a deep sweep and strong regeneration.', ['MXR M117 Flanger']],
  25: ['A throbbing, liquid photocell vibe, chorus or vibrato, the late 60s psychedelic sound.', ['Shin-ei Uni-Vibe']],
  26: ['A pitch vibrato (the pitch wobbles, no dry signal), from a gentle warble to seasick; RISE ramps it in.', ['Boss VB-2']],
  27: ['A classic tremolo that pulses the volume, with a choice of wave shapes.', ['Boss TR-2']],
  39: ['An envelope filter and auto wah: the wah follows how hard you pick, or moves on its own at RATE.', ['Boss AW-3']],
  41: ['A vintage phaser with 6 or 10 stages and regeneration, sweeping on its own or parked at a MANUAL position.', ['Foxx Foot Phaser']],
  52: ['A rotating speaker with a horn and a drum that glide between slow and fast.', ['Leslie 122 rotary speaker', 'Strymon Lex']],
  53: ['A ring modulator: it multiplies your guitar with a tone for metallic, bell-like and robotic sounds.', ['Moog Moogerfooger MF-102']],
  55: ['A harmonic tremolo: lows and highs pulse in opposite phase, a softer, more phasey pulse.', ['Fender brownface amp harmonic vibrato']],
  67: ['A classic foot wah, swept from heel to toe; with EXP ON it follows an expression pedal over MIDI.', ['Dunlop Cry Baby']],
  77: ['A second guitar from the one you play: a slightly late, drifting copy, like a double-tracked take.', ['TC Electronic Mimiq']],
  82: ['A rhythmic tremolo that chops the sound in patterns, synced to tap tempo.', ['Boss SL-2 Slicer']],
  87: ['A resonant envelope filter for funk and slap bass that opens with your attack.', ['Musitronics Mu-Tron III', 'Electro-Harmonix Q-Tron']],
  91: ['A momentary killswitch or rhythmic chopper: hold the switch to cut the sound in and out at RATE.', []],
  92: ['A momentary tape or turntable stop: hold it and the sound slows to a halt, release it and it spins back up.', ['Image-Line Gross Beat']],
  93: ['A momentary micro-looper: hold it to repeat the last few milliseconds as a stuttering, glitchy loop.', ['Chase Bliss Mood', 'Hologram Electronics Microcosm']],
  95: ['An auto panner: the guitar swings between the speakers, with a little random drift (needs stereo output).', ['Airwindows AutoPan']],
  97: ['A momentary pitch dive or rise: hold it and the pitch glides up to two octaves away, then back.', ['DigiTech Ricochet']],
  98: ['A momentary filter sweep, like a wah you hold instead of rock, in wah, low-pass or high-pass mode.', []],
  99: ['A momentary runaway feedback: hold it for a noisy, self-oscillating wash.', []],
  106: ['A thick string-machine chorus with four voices.', ['Airwindows ChorusEnsemble', 'ARP Solina String Ensemble chorus']],
  107: ['The wobble of a worn tape transport on its own, with no echo or reverb.', ['Airwindows Flutter2']],
  108: ['A vowel formant filter that makes the guitar "talk" (A, E, I, O, U); it can glide between two vowels while you hold the switch.', ['Electro-Harmonix Talking Machine', 'talk box']],
  // DYNAMICS / EQ
  29: ['A classic squashy compressor: even level, long sustain and a clicky attack, great for clean funk and country.', ['MXR M102 Dyna Comp']],
  30: ['A transparent compressor with a BLEND to keep your pick attack; PICKUP BASS sets it up for bass.', ['Keeley Compressor Plus']],
  31: ['A nine-band graphic EQ, ±15 dB per octave band, plus output level.', ['MXR M108S Ten Band EQ']],
  32: ['A noise suppressor that removes hiss and hum without cutting the decay of your notes.', ['Boss NS-2']],
  35: ['An adaptive noise suppressor that only works on the noisy bands, more transparent than a gate.', ['Boss NS-1X']],
  36: ['A three-band compressor: lows, mids and highs are compressed separately, for an even, polished sound.', ['FabFilter Pro-MB']],
  58: ['A volume swell: each note fades in after a pause, for violin-like, bowed sounds.', ['Boss SG-1 Slow Gear']],
  59: ['A five-band graphic EQ voiced like a classic California lead amp, made for the "V" curve after an amp.', ['Mesa/Boogie Mark IIC+ graphic EQ']],
  116: ['A seven-band graphic EQ for bass with the GEB-7\'s bands, 50 Hz to 10 kHz, ±15 dB each, plus output level.', ['Boss GEB-7']],
  83: ['A smooth optical studio compressor, a gentle leveller with a soft attack and a two-stage release.', ['Teletronix LA-2A']],
  89: ['A de-esser: it tames harsh picked or sung "S" sounds in the 4 to 10 kHz range.', ['FabFilter Pro-DS']],
  90: ['An exciter that adds harmonics above TUNE for more air and presence.', ['Aphex Aural Exciter']],
  102: ['A transient shaper: it brings the pick attack up or down without compressing.', ['Airwindows Point', 'SPL Transient Designer']],
  103: ['A gate that closes by filtering instead of cutting: the top rolls off and the bottom thins out as the note dies.', ['Airwindows Gatelope']],
  104: ['A sagging power supply: loud playing sinks and compresses like a tired amp or a dying battery.', ['Airwindows PowerSag2']],
  // UTILITY / CAB (more)
  37: ['A high-pass and low-pass filter in one block, to trim rumble and fizz.', []],
  38: ['A low-pass filter (older presets; HIGH/LOW PASS replaces it).', []],
  44: ['Makes an electric guitar sound like an acoustic, with body, top and four modes.', ['Boss AC-3']],
  78: ['A switch for everything after it: OFF sends the signal straight to the output, so delays and reverbs after it ring out.', ['Zoom MS-50G LineSel']],
  79: ['A switch and a blend for everything before it: mix the clean guitar with the blocks before it, or play clean only.', ['RainSel (community variation of the Zoom LineSel)']],
  84: ['Splits the chain into two parallel paths, for two amps at once; a RAINSEL after it joins them.', []],
  // AMP / CAPTURE
  33: ['Plays a NAM amp capture that you converted on the website (MODEL picks it). It is an approximation of the capture, not native NAM.', ['Neural Amp Modeler (NAM)']],
  45: ['A sparkling American clean amp with a touch of grit when pushed.', ["Fender '65 Deluxe Reverb"]],
  46: ['A loud, very clean American amp with lots of headroom.', ['Fender Twin Reverb']],
  47: ['A chimey British class A amp; CUT darkens the top.', ['Vox AC30 Top Boost']],
  48: ['A clean, flat solid-state jazz amp that stays clean at any volume.', ['Roland JC-120 Jazz Chorus']],
  49: ['A British crunch amp, the classic 80s rock sound.', ['Marshall JCM800']],
  50: ['A modern high-gain amp with tight, heavy lows.', ['Mesa/Boogie Dual Rectifier']],
  51: ['A high-gain amp with a hot, saturated "brown sound".', ['EVH 5150']],
  61: ['A three-channel 100 W lead amp: clean, crunch and a smooth, singing lead.', ['Soldano SLO-100']],
  85: ['A bass DI preamp with a clean blend and a drive that keeps the lows tight, plus a three-band EQ.', ['Tech 21 SansAmp Bass Driver DI', 'Ampeg SVT']],
  // PITCH
  28: ['A polyphonic octaver: adds an octave below and an octave above, chords included.', ['Electro-Harmonix POG / Micro POG']],
  34: ['Tunes the whole guitar down by a half step to three steps, chords included, without retuning.', ['DigiTech Drop']],
  66: ['A bass line from the guitar, one octave down, like an analog octave divider. Single notes only.', ['Boss OC-2']],
  86: ['One and two octaves down from an analog-style divider, for bass or guitar. Single notes only.', ['Boss OC-2']],
  101: ['Controlled amp feedback: hold a note and a singing harmonic swells in, like feedback from a loud amp.', ['DigiTech FreqOut']],
  105: ['A gritty pitch shifter that sounds like an old sampler, -12 to +12 semitones; BEND on an expression pedal works like a whammy.', ['Airwindows PitchNasty', 'DigiTech Whammy']],
};

// The 48 kHz firmware's NAM block runs the capture itself.
const NATIVE = { 33: ['Runs a NAM A2 Lite capture on the pedal\'s second processor; the DSP percent counts only its link and tone controls. Add an IR block for the cabinet: it stays right after the NAM. Load captures under NAMs & IRs; without one the guitar passes through unchanged.', ['Neural Amp Modeler (NAM)']] };
let native = false;
/** Describe the effects of the 48 kHz firmware, or of the regular one (live.js useCatalog). */
export const useNativeInfo = on => { native = !!on; };
/** { about, like[] } for an effect type, or null when there is none. */
export function effectInfo(type) {
  const e = (native && NATIVE[type]) || INFO[type];
  return e ? { about: e[0], like: e[1] } : null;
}

/** Words that find an effect by what it resembles ("tube screamer", "big muff"), for the effects search. */
export const likeText = type => (INFO[type]?.[1] || []).join(' ');

/** One line for a tooltip: what it does, then what it resembles. */
export function infoLine(type) {
  const i = effectInfo(type);
  return i ? i.about + (i.like.length ? ` ${LIKE}: ${i.like.join(', ')}.` : '') : '';
}

const mk = (tag, cls, text) => { const n = document.createElement(tag); if (cls) n.className = cls; if (text != null) n.textContent = text; return n; };
/** Mark an element whose text is a name (pedal, plugin, effect): the interface translation leaves it as written. */
const keep = n => { n.setAttribute('data-i18n-skip', ''); return n; };

/** The references, as a block: "Similar to / inspired by" and the names (never translated). */
export function likeBlock(type) {
  const i = effectInfo(type);
  if (!i?.like.length) return null;
  const box = mk('p', 'fx-about-like');
  box.append(mk('span', 'fx-about-likelabel', LIKE));
  i.like.forEach((n, k) => { if (k) box.append(keep(mk('span', 'fx-about-sep', ' · '))); box.append(keep(mk('span', 'fx-about-name', n))); });
  return box;
}

let dialog = null;
/** Open the info panel for effect `type` (name and family from the effects catalog), over whatever is open. */
export function openEffectInfo(type, catalog, color) {
  const e = catalog?.effects?.[type], i = effectInfo(type);
  if (!e || typeof document === 'undefined') return null;
  if (!dialog) {
    dialog = mk('dialog', 'fx-about');
    dialog.id = 'fx-about'; dialog.setAttribute('aria-labelledby', 'fx-about-title');
    dialog.addEventListener('click', ev => { if (ev.target === dialog) dialog.close(); });   // a press on the backdrop closes it
    document.body.append(dialog);
  }
  dialog.replaceChildren();
  dialog.style.setProperty('--effect-color', color || catalog.colors?.[e.category] || '#4ec3ff');
  const head = mk('div', 'fx-about-head'), titles = mk('div', 'fx-about-titles');
  const h = keep(mk('h2', '', e.name)); h.id = 'fx-about-title';
  titles.append(mk('div', 'eyebrow', catalog.categories?.[e.category] || ''), h);
  const close = mk('button', 'btn ghost small fx-about-close', '✕'); close.type = 'button'; close.setAttribute('aria-label', 'Close'); close.onclick = () => dialog.close();
  head.append(titles, close);
  dialog.append(head);
  dialog.append(mk('p', 'fx-about-text', i?.about || 'No description yet.'));
  const like = likeBlock(type); if (like) dialog.append(like);
  const tip = tipFor(type);
  if (tip) { const p = mk('p', 'fx-about-tip'); p.append(mk('span', 'fx-about-likelabel', 'Tip'), mk('span', '', tip)); dialog.append(p); }
  if (e.params?.length) {
    // The controls particular to this effect (and the shared INSTR, TAIL...) with what they do; the plain
    // ones (LEVEL, MIX...) by name only, on one line after them.
    const box = mk('div', 'fx-about-controls'), list = mk('dl', 'fx-about-knobs'), notes = controlNotes(type, e.params);
    const named = new Set(notes.map(([n]) => n)), plain = e.params.map(x => x.name).filter(n => !named.has(n));
    box.append(mk('span', 'fx-about-likelabel', 'Controls'));
    for (const [name, text] of notes) { const row = mk('div', 'fx-about-knob'); row.append(keep(mk('dt', '', name)), mk('dd', '', text)); list.append(row); }
    if (notes.length) box.append(list);
    if (plain.length) box.append(keep(mk('p', 'fx-about-plain', plain.join(', '))));
    dialog.append(box);
  }
  if (like) dialog.append(mk('p', 'fx-about-note', NOTE));
  if (!dialog.open) { try { dialog.showModal(); } catch { dialog.setAttribute('open', ''); } }
  close.focus?.();
  return dialog;
}

/** A small "i" button that opens the info panel; it never starts a drag or presses the card it sits on. */
export function infoButton(type, catalog, className = 'fx-infobtn') {
  if (!effectInfo(type)) return null;
  const e = catalog?.effects?.[type], b = mk('button', className, 'i');
  b.type = 'button'; b.setAttribute('aria-label', `About ${e?.name || 'this effect'}: what it does and similar pedals`); b.title = 'What it does and similar pedals';
  b.draggable = false;
  b.onpointerdown = ev => { ev.stopPropagation(); const card = b.parentElement; if (card?.draggable) { card.draggable = false; addEventListener('pointerup', () => { card.draggable = true; }, { once: true }); } };
  b.onkeydown = ev => { if (ev.key === 'Enter' || ev.key === ' ') ev.stopPropagation(); };
  b.onclick = ev => { ev.stopPropagation(); ev.preventDefault(); openEffectInfo(type, catalog); };
  return b;
}
