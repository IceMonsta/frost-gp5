"""The website's catalog (web/effects.json) and the overlay sizes it copies (tools/overlay_bytes.json) agree with the
firmware sources: every effect has a DSP cost, every effect whose code is an overlay module has its code size, and the
size file lists exactly the modules of firmware/dsp/firmware.h FROST_OVL_MODULES. On 2026-12-16 the size file still
had 65 modules against the image's 81, and FILTRAMP and 105-108 had no code size, so the website admitted chains
without counting their memory. This test does not build: a size that is stale but present passes. The firmware CI
job regenerates both files from the image it built and fails if they differ (.github/workflows/firmware.yml)."""
import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def enum_ids():
    ids = {}
    for body in re.findall(r'enum[^{;]*\{([^}]*)\}', (ROOT / 'engine/metadata.h').read_text(encoding='utf-8')):
        value = -1
        for item in re.sub(r'/\*.*?\*/', '', body, flags=re.S).split(','):
            name, _, given = (x.strip() for x in item.partition('='))
            if not name:
                continue
            value = value + 1 if not given else int(given.rstrip('u'), 0) if given[0].isdigit() else ids[given]
            ids.setdefault(name, value)
    return ids


class CatalogSizesTest(unittest.TestCase):
    def setUp(self):
        self.catalog = json.loads((ROOT / 'web/effects.json').read_text(encoding='utf-8'))['effects']
        self.sizes = json.loads((ROOT / 'tools/overlay_bytes.json').read_text(encoding='utf-8'))
        source = (ROOT / 'firmware/dsp/firmware.h').read_text(encoding='utf-8')
        block = re.search(r'#define FROST_OVL_MODULES\(M\)(?:[^\n]*\\\n)+[^\n]*', source).group(0)
        ids = enum_ids()
        self.modules = [ids[n] for n in re.findall(r'M\(\w+,(FROST_\w+),', block)]
        self.amp_heads = range(ids['FROST_DELUXE'], ids['FROST_5150'] + 1)   # frost_ovl_type: clean ones DELUXE's module,
        self.lead = ids['FROST_JCM800']   # the lead ones (JCM800 on) JCM800's (ampleads, 2026-12-17)

    def module_of(self, kind):
        if kind in self.amp_heads:
            return self.lead if kind >= self.lead and self.lead in self.modules else self.amp_heads[0]
        return kind

    def test_ring_parts_have_their_sizes(self):
        """2026-12-20: the ring parts (firmware.h FROST_OVL_RING_MODULES, effects/delay/delay.h FROST_RING_PARTS): a
        size each in tools/overlay_bytes.json "ring", copied as ringCode, a module name in tools/prepare_gp5.py and one
        of the types that can share the ring (a tail delay, or CLEARCOAT, VERBITY2, SHIMMER or REVERSE, the owners with two
        parts), or DUCKVERB, which may play from the reverb workspace (option 2)."""
        source = (ROOT / 'firmware/dsp/firmware.h').read_text(encoding='utf-8')
        rows = re.findall(r'M\((\w+),(FROST_\w+),', re.search(r'#define FROST_OVL_RING_MODULES\(M\)[^\n]*', source).group(0))
        ids = enum_ids()
        ring = {ids[n] for _, n in rows}
        self.assertEqual(ring, {ids[n] for n in ('FROST_DM2', 'FROST_TAPE', 'FROST_PINGPONG', 'FROST_CLEARCOAT', 'FROST_VERBITY2',
                                             'FROST_DUCKVERB', 'FROST_SHIMMER', 'FROST_REVERSE')})
        self.assertEqual(sorted(int(k) for k in self.sizes.get('ring', {})), sorted(ring))
        prepare = (ROOT / 'tools/prepare_gp5.py').read_text(encoding='utf-8')
        for name, kind in rows:
            with self.subTest(module=name):
                self.assertIn(f"'{name}'", prepare)
                self.assertEqual(self.catalog[str(ids[kind])].get('ringCode'), [f'{ids[kind]}r', self.sizes['ring'][str(ids[kind])]])

    def test_every_effect_has_a_cost(self):
        missing = [v['short'] for v in self.catalog.values() if not v.get('load')]
        self.assertEqual(missing, [], 'effects without a load_budget.h cost in web/effects.json')

    def test_size_file_lists_the_modules(self):
        self.assertEqual(sorted(int(k) for k in self.sizes['bytes']), sorted(self.modules),
                         'tools/overlay_bytes.json is from another module table: run tools/overlay_bytes.py on a new image')
        self.assertTrue(all(n > 0 and n % 8 == 0 for n in self.sizes['bytes'].values()))

    def test_every_overlay_effect_has_its_code_size(self):
        for key, effect in self.catalog.items():
            kind = int(key)
            module = self.module_of(kind)
            with self.subTest(effect=effect['short']):
                if module in self.modules:
                    self.assertEqual(effect.get('code'), [module, self.sizes['bytes'][str(module)]],
                                     'run tools/export_effects.py after tools/overlay_bytes.py')
                else:
                    self.assertNotIn('code', effect)   # resident code takes nothing of the pool


class NativeCatalogSizesTest(CatalogSizesTest):
    """The same for the experimental 48 kHz build: web/effects-48k.json and tools/overlay_bytes_48k.json."""
    def setUp(self):
        super().setUp()
        catalog = json.loads((ROOT / 'web/effects-48k.json').read_text(encoding='utf-8'))
        self.assertEqual(catalog['rate'], 48000)   # web/live.js tells the two catalogs apart by it
        self.regular, self.catalog = self.catalog, catalog['effects']
        self.sizes = json.loads((ROOT / 'tools/overlay_bytes_48k.json').read_text(encoding='utf-8'))

    def test_both_builds_have_the_same_effects(self):
        self.assertEqual(set(self.catalog), set(self.regular), 'run tools/export_effects.py')


if __name__ == '__main__':
    unittest.main()
