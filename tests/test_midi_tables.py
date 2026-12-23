"""docs/MIDI Command.md 'Effect control lookup': one row per effect of web/effects-48k.json, in its category's
section, with the effect's controls in order (the positions a MIDI controller addresses)."""
import json,re,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class MidiTableTests(unittest.TestCase):
    def test_every_effect_has_its_controls_in_order(self):
        cat=json.loads((ROOT/'web/effects-48k.json').read_text(encoding='utf-8'))
        doc=(ROOT/'docs/MIDI Command.md').read_text(encoding='utf-8')
        lookup=doc.split('## Effect control lookup',1)[1].split('\n## ',1)[0]
        parts=re.split(r'(?m)^### .*$',lookup)[1:]
        self.assertEqual(len(parts),len(cat['categories']))
        rows={}
        for i,body in enumerate(parts):
            for m in re.finditer(r'(?m)^\| ([A-Z0-9][^|]*?) \| (\*\*0 .*)\|$',body):
                self.assertNotIn(m.group(1),rows,m.group(1));rows[m.group(1)]=(i,re.findall(r'\*\*\d+ ([^*]+)\*\*',m.group(2)))
                indices=[int(n) for n in re.findall(r'\*\*(\d+) ',m.group(2))]
                self.assertEqual(indices,list(range(len(indices))),m.group(1))
        shorts=set()
        for t,e in cat['effects'].items():
            s=e['short'];shorts.add(s)
            self.assertIn(s,rows,f'type {t} {s} has no row')
            self.assertEqual(rows[s],(e['category'],[p['name'] for p in e['params']]),f'type {t} {s}')
        self.assertEqual(set(rows)-shorts,set())
if __name__=='__main__':unittest.main()
