"""The effects were tuned at 44.1 kHz and retuned for 48 kHz (2026-12-23): each must keep the level and tone it had there
(tests/fixtures/effect_levels_44k.json: three settings, four bands, dB) and run without a fault. Of an effect added
later only the faults are checked."""
import ctypes as ct,json,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
SKIP={b'NAM'}   # the controller plays it
LIMIT=1.2      # dB in any band
WIDER=3.5      # for WIDE
# Reverbs and echoes: each tone meets other echoes when a length rounds to whole samples. HLPF: its high-pass set to
# 15 kHz is closer to the top at 44.1 kHz, where a digital filter's slope is steeper.
WIDE={b'SPACE',b'SHIMMER',b'REVERSE',b'DUCKVERB',b'HLPF'}

class NativeRateTests(unittest.TestCase):
    def test_every_effect_keeps_its_level_and_tone(self):
        c=ct.CDLL(str(build(ROOT/('build/native_rate'+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/native_rate_host.c')))
        c.rate_name.restype=ct.c_char_p;want=json.loads((ROOT/'tests/fixtures/effect_levels_44k.json').read_text());seen=set()
        for t in range(c.rate_effects()):
            name=c.rate_name(t)
            if name in SKIP:continue
            seen.add(name.decode());b=(ct.c_float*4)()
            for s in range(3):
              with self.subTest(effect=name.decode(),setting=s):
                self.assertEqual(c.rate_levels(t,s,b),0)
                if name.decode() not in want:continue
                d=[y-x for x,y in zip(want[name.decode()][s],b)]
                if os.environ.get('FROST_RATE_PRINT'):print(t,s,name.decode(),[round(v,2) for v in d])
                self.assertLess(max(map(abs,d)),WIDER if name in WIDE else LIMIT,[round(v,2) for v in d])
        self.assertLessEqual(set(want),seen)

if __name__=='__main__':unittest.main()
