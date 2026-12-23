"""FREEZE (effects/freeze, ID 70): HOLD freezes 186 ms of the input as a pad; the
dry signal always passes at unity. Host evidence only, no pedal claims."""
import ctypes as ct, json, math, os, sys, unittest
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from host import build
FREEZE = 70
FS = 48000
HOLD, RISE, FALL, TONE, LEVEL, FOOT, STACK = range(7)


def sine(f, n, a=.25, start=0):
    return [a * math.sin(2 * math.pi * f * (start + i) / FS) for i in range(n)]


def rms(x):
    return math.sqrt(sum(v * v for v in x) / len(x)) if x else 0.0


def power(y, f):
    """Amplitude within a few Hz of f (the grains smear a tone a little)."""
    best = 0.0
    for part in range(0, len(y) - 4095, 4096):
        seg = y[part:part + 4096]
        re = sum(v * math.cos(2 * math.pi * f * i / FS) for i, v in enumerate(seg))
        im = sum(v * math.sin(2 * math.pi * f * i / FS) for i, v in enumerate(seg))
        best += (2 * math.hypot(re, im) / len(seg)) ** 2
    return math.sqrt(best / max(1, len(y) // 4096))


class FreezeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c = cls.c = ct.CDLL(str(build(ROOT / ('build/freeze_tests.dll' if os.name == 'nt' else 'build/freeze_tests.so'),
                                      ROOT / 'tests/new_effects_host.c')))
        c.ne_set.argtypes = [ct.c_uint, ct.c_float]
        for f in (c.ne_render, c.ne_render_freeze_block):
            f.argtypes = [ct.POINTER(ct.c_float), ct.POINTER(ct.c_float), ct.c_uint]
        c.lib_bound.restype = ct.c_float

    def run_(self, x, block):
        a = (ct.c_float * len(x))(*x); b = (ct.c_float * len(x))()
        (self.c.ne_render_freeze_block if block else self.c.ne_render)(a, b, len(x))
        return list(b)

    def setp(self, **kw):
        for k, v in kw.items():
            self.assertEqual(self.c.ne_set(globals()[k.upper()], v), 1, k)

    def test_registry_workspace_and_catalog(self):
        c = self.c
        self.assertGreater(c.lib_effect_count(), FREEZE)   # registered (later effects come after it)
        self.assertEqual(c.lib_parameter_count(FREEZE), 7)
        self.assertEqual(c.lib_workspace(FREEZE), 2)      # the delay workspace, as SHIMMER
        self.assertEqual(c.lib_category(FREEZE), 3)       # REVERB
        d = json.loads((ROOT / 'web/effects-48k.json').read_text())
        e = d['effects'][str(FREEZE)]
        self.assertEqual(e['short'], 'FREEZE')
        self.assertEqual([p['name'] for p in e['params']], ['HOLD', 'RISE', 'FALL', 'TONE', 'LEVEL', 'FOOT', 'STACK'])
        self.assertEqual([p['initial'] for p in e['params']], [0, 25, 40, 65, 60, 1, 0])
        self.assertEqual(e['params'][5]['labels'], ['BYPASS', 'LATCH', 'MOMENT'])
        self.assertEqual(e['params'][0]['labels'], ['OFF', 'ON'])
        self.assertIn(FREEZE, d['picker'][3])

    def test_dry_passes_at_unity_with_hold_off(self):
        for block in (False, True):
            self.c.ne_reset(FREEZE)
            x = sine(330, FS // 2)
            y = self.run_(x, block)
            self.assertEqual(y, [float(ct.c_float(v).value) for v in x], block)

    def test_hold_sustains_after_the_input_stops_and_fades_when_released(self):
        for block in (False, True):
            c = self.c
            c.ne_reset(FREEZE)
            self.setp(hold=0, rise=0, fall=30, tone=100, level=100)   # RISE 10 ms; FALL about 100 ms
            n0 = FS // 2
            self.run_(sine(220, n0), block)                           # record
            self.setp(hold=1)
            self.run_(sine(220, FS // 10, start=n0), block)           # freeze while still playing
            held = self.run_([0.0] * FS, block)                       # the input stops: the pad goes on
            self.assertGreater(rms(held[:FS // 4]), .08, block)
            self.assertGreater(rms(held[-FS // 4:]), .08, block)      # still there a second later
            # no clicks while it loops: steps between samples stay near a 220 Hz sine's own
            self.assertLess(max(abs(held[i + 1] - held[i]) for i in range(len(held) - 1)), .05, block)
            self.setp(hold=0)
            fade = self.run_([0.0] * 2 * FS, block)                   # released: it fades to nothing
            self.assertGreater(rms(fade[:441]), .02, block)           # FALL, not a cut
            self.assertLess(max(abs(v) for v in fade[-FS // 4:]), 1e-4, block)

    def test_preset_loaded_with_hold_on_does_not_freeze_silence(self):
        c = self.c
        c.ne_reset(FREEZE)
        self.setp(hold=1, rise=0, level=100)
        x = sine(330, FS // 2)
        self.assertEqual(self.run_(x, True), [float(ct.c_float(v).value) for v in x])

    def test_hold_again_while_fading_crossfades_without_a_jump(self):
        c = self.c
        c.ne_reset(FREEZE)
        self.setp(hold=0, rise=0, fall=100, tone=100, level=100)      # FALL 4 s: still loud when HOLD returns
        self.run_(sine(220, FS // 2), True)
        self.setp(hold=1); self.run_(sine(220, FS // 10, start=FS // 2), True)
        self.setp(hold=0); self.run_(sine(330, FS // 2, start=0), True)   # a new note recorded while the first fades
        self.setp(hold=1)
        y = self.run_([0.0] * (FS // 2), True)
        self.assertLess(max(abs(y[i + 1] - y[i]) for i in range(len(y) - 1)), .06)
        self.assertGreater(rms(y[-FS // 8:]), .05)

    def freeze_note(self, f, secs=.5):
        """Play f with HOLD off, press HOLD while it still sounds, then stop playing."""
        self.setp(hold=0); self.run_(sine(f, int(FS * secs)), True)
        self.setp(hold=1); self.run_(sine(f, FS // 5), True)

    def test_every_press_holds_the_note_just_played(self):
        # was: the third press brought back the first note (the old pad blocked the recording)
        for fall, gap in ((40, .5), (100, .5), (100, 8.0), (40, 8.0)):
            self.c.ne_reset(FREEZE)
            self.setp(hold=0, rise=0, fall=fall, tone=100, level=100, stack=0)
            for note in (220, 330, 440, 277):
                self.freeze_note(note)
                y = self.run_([0.0] * int(FS * gap), True)[-FS // 4:]
                others = max(power(y, f) for f in (220, 330, 440, 277) if f != note)
                self.assertGreater(power(y, note), 4 * others, (fall, gap, note))

    def test_pressing_again_at_once_brings_the_latest_pad_back(self):
        self.c.ne_reset(FREEZE)
        self.setp(hold=0, rise=0, fall=100, tone=100, level=100)
        self.freeze_note(220)
        self.freeze_note(440)
        self.setp(hold=0); self.run_([0.0] * (FS // 20), True)     # 50 ms: nothing new recorded yet
        self.setp(hold=1)
        y = self.run_([0.0] * (2 * FS), True)                      # the two swell in turns: over two seconds
        self.assertGreater(power(y, 440), 4 * power(y, 220))

    def test_capture_waits_past_the_pick_attack(self):
        self.c.ne_reset(FREEZE)
        self.setp(hold=0, rise=0, tone=100, level=100)
        self.run_([0.0] * FS, True)
        self.setp(hold=1)                                          # pressed before the note starts
        self.run_(sine(330, FS // 5), True)
        self.assertGreater(rms(self.run_([0.0] * FS, True)[-FS // 4:]), .04)

    def test_stack_adds_the_new_note_to_the_old_pad(self):
        got = {}
        for stack in (0, 1):
            self.c.ne_reset(FREEZE)
            self.setp(hold=0, rise=0, fall=100, tone=100, level=100, stack=stack)
            self.freeze_note(220)
            self.freeze_note(330)                                  # the 220 pad is still fading
            y = self.run_([0.0] * FS, True)[-FS // 2:]
            got[stack] = power(y, 220) / power(y, 330)
        self.assertLess(got[0], .25)
        self.assertGreater(got[1], .3)

    def test_stacking_over_and_over_stays_bounded(self):
        self.c.ne_reset(FREEZE)
        self.setp(hold=0, rise=0, fall=100, tone=100, level=100, stack=1)
        for i in range(14):
            self.freeze_note((220, 277, 330, 440)[i % 4], .3)
            y = self.run_([0.0] * (FS // 5), True)
            self.assertLess(max(abs(v) for v in y), 1.5, i)

    def test_long_hold_is_steady_with_no_dc_and_no_runaway(self):
        self.c.ne_reset(FREEZE)
        self.setp(hold=0, rise=0, tone=100, level=100)
        self.run_([v + .1 for v in sine(110, FS // 2)], True)      # with DC on the input
        self.setp(hold=1); self.run_([v + .1 for v in sine(110, FS // 5)], True)
        y = self.run_([0.0] * 20 * FS, True)
        levels = [rms(y[i * FS:(i + 1) * FS]) for i in range(1, 20)]
        self.assertGreater(min(levels), .03)
        self.assertLess(max(levels) / min(levels), 2.0)
        self.assertLess(max(abs(v) for v in y), 1.0)
        self.assertLess(abs(sum(y[-10 * FS:]) / (10 * FS)), .002)

    def test_pad_volume_is_even_from_note_to_note(self):
        levels = []
        for note in (165, 220, 247, 330, 392, 440, 587):
            self.c.ne_reset(FREEZE)
            self.setp(hold=0, rise=0, tone=100, level=100)
            self.freeze_note(note)
            levels.append(rms(self.run_([0.0] * 3 * FS, True)[FS:]))
        self.assertLess(max(levels) / min(levels), 2.0, levels)    # within 6 dB (was about 20 dB)

    def test_block_equals_sample_entry(self):
        out = []
        for block in (False, True):
            self.c.ne_reset(FREEZE)
            y = []
            for hold, f, stack in ((0, 220, 0), (1, 220, 0), (0, 330, 1), (1, 330, 1), (0, 440, 0), (1, 440, 0)):
                self.setp(hold=hold, rise=10, fall=60, tone=65, level=80, stack=stack)
                y += self.run_(sine(f, 64 * 220), block)
            out.append(y)
        self.assertEqual(out[0], out[1])

    def test_stereo_spreads_the_pad_and_sums_to_mono(self):
        c = self.c
        fp = ct.POINTER(ct.c_float)
        c.ne_stereo.argtypes = [ct.c_uint, ct.c_uint]
        c.ne_render_stereo.argtypes = [fp, fp, fp, ct.c_uint]

        def render(stereo):
            c.ne_reset(FREEZE); c.ne_stereo(stereo, 1)
            left, right = [], []
            for hold, x in ((0, sine(220, FS // 2)), (1, sine(220, FS // 5)), (1, [0.0] * FS), (0, [0.0] * FS)):
                self.setp(hold=hold, rise=0, tone=80, level=100)
                a = (ct.c_float * len(x))(*x); l = (ct.c_float * len(x))(); r = (ct.c_float * len(x))()
                c.ne_render_stereo(a, l, r, len(x))
                left += list(l); right += list(r)
            return left, right
        try:
            mono, same = render(0)
            left, right = render(1)
        finally:
            c.ne_stereo(0, 1)
        self.assertEqual(mono, same)
        self.assertGreater(rms([l - r for l, r in zip(left, right)][FS:2 * FS]), .02)
        self.assertLess(max(abs((l + r) / 2 - m) for l, r, m in zip(left, right, mono)), 1e-6)


if __name__ == '__main__':
    unittest.main()
