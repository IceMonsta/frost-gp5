"""tools/flash_wizard.py with a fake gp5tool and a fake pedal: the double backup
must agree before anything is flashed, a bad or non-stock image sends nothing,
the stock SHA-256 is enforced, and the pedal is read back after the flash."""
import json
import sys
import tempfile
import types
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import flash_wizard as W


def fake_gp(lines, mode='open firmware', after='open firmware', bad=False, fail=False):
    gp = types.SimpleNamespace(MODE_OPEN='open firmware', MODE_STOCK='stock firmware', MODE_LOADER='update mode',
                               MODE_SILENT='firmware that does not answer', NAMES={0x62: 'app', 0x63: 'dsp', 0x66: 'models'},
                               flashed=[])
    class Problem(Exception): pass
    gp.Problem = Problem
    gp.MidiPorts = lambda: 'ports'
    def inspect(blob):
        if bad: raise Problem('not a valid GP-5 firmware image')
        return [(0x62, b'a'), (0x63, b'd'), (0x66, b'm')], lines
    gp.inspect = inspect
    gp.pick = lambda sections, names: list(sections)
    gp.find = lambda ports: ('GP-5', mode)
    def flash(ports, chosen, say):
        if fail: raise Problem('the loader does not answer')
        gp.flashed.append([t for t, _ in chosen]); return after
    gp.flash = flash
    return gp


class FakeStore:
    reads = []          # contents returned by successive backup() calls
    def __init__(self, pedal): self.p = pedal
    def backup(self):
        data = FakeStore.reads.pop(0)
        return json.dumps(dict(format='frost-backup', version=1, storage=3, created='t%d' % len(FakeStore.reads), files=[dict(kind='pst', g=0, data=data)]))


class FakePedal:
    def __init__(self, who='frost', storage=3): self.w, self.s = who, storage
    def who(self): return (1, self.w)
    def storage(self): return self.s


STOCK_LINES = ['  app       0x62     5000 bytes  stock V1.0.6', '  dsp       0x63     9000 bytes  stock V1.0.6', '  models    0x66     7000 bytes  stock V1.0.6']
OPEN_LINES = ['  app       0x62     5000 bytes  not stock V1.0.6', '  dsp       0x63     9000 bytes  not stock V1.0.6', '  models    0x66     7000 bytes  stock V1.0.6']


class FlashWizardTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(); self.out = Path(self.tmp.name)
        self.said = []
    def tearDown(self): self.tmp.cleanup()
    def run_flash(self, gp, reads, yes=True, ask=lambda q: 'no', stock=False, pedal=None):
        FakeStore.reads = list(reads)
        return W.run_flash(gp, b'image', self.out, lambda: pedal or FakePedal(), FakeStore, self.said.append, ask,
                           yes=yes, stock=stock, wait=0)

    def test_content_hash_ignores_timestamp_only(self):
        a = json.dumps(dict(format='frost-backup', version=1, created='x', files=[1]))
        b = json.dumps(dict(format='frost-backup', version=1, created='y', files=[1]), indent=3)
        c = json.dumps(dict(format='frost-backup', version=1, created='x', files=[2]))
        self.assertEqual(W.content_hash(a), W.content_hash(b)); self.assertNotEqual(W.content_hash(a), W.content_hash(c))

    def test_flash_backs_up_twice_flashes_all_and_reads_back(self):
        gp = fake_gp(OPEN_LINES)
        ok, msg, path = self.run_flash(gp, ['AAAA', 'AAAA', 'AAAA'])
        self.assertTrue(ok, msg); self.assertEqual(gp.flashed, [[0x62, 0x63, 0x66]])
        self.assertTrue(path.exists()); side = Path(str(path) + '.sha256').read_text()
        self.assertIn(W.sha256_file(path), side); self.assertIn(W.content_hash(path.read_text()), side)
        self.assertIn('read the same', msg)

    def test_reads_that_differ_stop_before_flash(self):
        gp = fake_gp(OPEN_LINES)
        with self.assertRaises(W.Stop) as e: self.run_flash(gp, ['AAAA', 'AAAB'])
        self.assertIn('Nothing was flashed', str(e.exception)); self.assertEqual(gp.flashed, []); self.assertEqual(list(self.out.iterdir()), [])

    def test_bad_image_sends_nothing_and_reads_nothing(self):
        gp = fake_gp(OPEN_LINES, bad=True)
        with self.assertRaises(W.Stop): self.run_flash(gp, [])
        self.assertEqual(gp.flashed, [])

    def test_confirmation_is_required_without_yes(self):
        gp = fake_gp(OPEN_LINES)
        with self.assertRaises(W.Stop) as e: self.run_flash(gp, ['AAAA', 'AAAA'], yes=False, ask=lambda q: 'y')
        self.assertEqual(str(e.exception), 'Nothing sent.'); self.assertEqual(gp.flashed, [])
        ok, _, _ = self.run_flash(gp, ['AAAA', 'AAAA', 'AAAA'], yes=False, ask=lambda q: ' YES ')
        self.assertTrue(ok)

    def test_changed_storage_after_flash_is_reported(self):
        ok, msg, _ = self.run_flash(fake_gp(OPEN_LINES), ['AAAA', 'AAAA', 'ZZZZ'])
        self.assertFalse(ok); self.assertIn('pedal_files.py restore', msg)

    def test_pedal_left_in_update_mode_is_reported(self):
        ok, msg, _ = self.run_flash(fake_gp(OPEN_LINES, after='update mode'), ['AAAA', 'AAAA'])
        self.assertFalse(ok); self.assertIn('update mode', msg)

    def test_flash_error_keeps_the_backup_path(self):
        with self.assertRaises(W.Stop) as e: self.run_flash(fake_gp(OPEN_LINES, fail=True), ['AAAA', 'AAAA'])
        self.assertIn('frost-backup-', str(e.exception))

    def test_stock_pedal_has_nothing_to_back_up(self):
        gp = fake_gp(OPEN_LINES, mode='stock firmware')
        ok, msg, path = self.run_flash(gp, [])
        self.assertTrue(ok, msg); self.assertIsNone(path); self.assertEqual(len(gp.flashed), 1)

    def test_restore_stock_needs_every_section_stock(self):
        gp = fake_gp(OPEN_LINES)
        with self.assertRaises(W.Stop) as e: self.run_flash(gp, [], stock=True)
        self.assertIn('not entirely stock', str(e.exception)); self.assertEqual(gp.flashed, [])
        gp = fake_gp(STOCK_LINES, after='stock firmware')
        ok, msg, path = self.run_flash(gp, ['AAAA', 'AAAA'], stock=True)
        self.assertTrue(ok, msg); self.assertTrue(path.exists())
        ok, msg, _ = self.run_flash(fake_gp(STOCK_LINES, after='open firmware'), ['AAAA', 'AAAA'], stock=True)
        self.assertFalse(ok); self.assertIn('not the stock firmware', msg)

    @unittest.skipUnless((ROOT / '.deps/OpenGP5/tools/gp5tool.py').exists(), 'OpenGP5 not fetched')
    def test_real_gp5tool_has_what_the_wizard_calls(self):
        gp, stage = W.load_gp5tool()
        for name in ('inspect', 'pick', 'find', 'flash', 'MidiPorts', 'Problem', 'NAMES', 'MODE_OPEN', 'MODE_STOCK', 'MODE_LOADER'):
            self.assertTrue(hasattr(gp, name), name)
        self.assertTrue((stage / 'tools/gp5_link.py').exists())
        with self.assertRaises(W.Stop): W.check_image(gp, b'not an image')

    def test_backups_never_overwrite(self):
        first = W.save_backup('{}', 'x', self.out, now=__import__('datetime').datetime(2026, 1, 2, 3, 4, 5))
        second = W.save_backup('{}', 'x', self.out, now=__import__('datetime').datetime(2026, 1, 2, 3, 4, 5))
        self.assertNotEqual(first, second); self.assertTrue(first.exists() and second.exists())

    def test_backup_refuses_a_pedal_without_frost(self):
        FakeStore.reads = []
        with self.assertRaises(W.Stop): W.read_twice(lambda: FakePedal(who='stock'), FakeStore, self.said.append)
        with self.assertRaises(W.Stop): W.read_twice(lambda: FakePedal(storage=1), FakeStore, self.said.append)

    def test_restore_stock_cli_checks_sha256_before_anything(self):
        image = self.out / 'valeton.bin'; image.write_bytes(b'stock image')
        real = W.load_gp5tool
        W.load_gp5tool = lambda stage=None: (fake_gp(STOCK_LINES), self.out)
        try:
            import contextlib, io
            buf = io.StringIO()
            with contextlib.redirect_stdout(buf):
                self.assertEqual(W.main(['restore-stock', str(image), '--sha256', '0' * 64, '--out', str(self.out)]), 1)
                self.assertEqual(W.main(['restore-stock', str(image), '--out', str(self.out)]), 1)
            self.assertIn('SHA-256 mismatch', buf.getvalue()); self.assertIn('valeton.bin.sha256', buf.getvalue())
        finally:
            W.load_gp5tool = real


if __name__ == '__main__':
    unittest.main()
