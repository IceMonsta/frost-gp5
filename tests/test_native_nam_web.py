"""web/native (the native NAM page's storage and converters), read back with tools/native_nam_files.py. Needs Node.js."""
import hashlib
import json
import re
import shutil
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import native_nam_files as files


@unittest.skipUnless(shutil.which("node"), "Node.js not installed")
class NativeNamWeb(unittest.TestCase):
    def test_storage_and_converters(self):
        run = subprocess.run(["node", str(ROOT / "tests/js/native_nam.mjs")], capture_output=True, text=True)
        self.assertEqual(run.returncode, 0, run.stderr)
        result = json.loads(run.stdout)
        flash, capture, cab = (bytes.fromhex(result[key]) for key in ("storage", "capture", "cab"))
        self.assertEqual(files.check_capture(capture), "Test amp")
        files.check_cab(cab)
        # NAM-Loader's own tools/a2r_export.py writes this file from the same made-up capture.
        self.assertEqual(hashlib.sha256(capture).hexdigest(), "4c04cc722731634a7f8f9f084b734ef735d4dde2f2d308fcb1d5e38877daee5b")

        def ask(payload):
            address = int.from_bytes(bytes(payload[2:6]), "little") - files.BASE
            return bytes((0x7E, 5, 1)) + flash[address:address + payload[6]]

        pedal = files.Pedal(ask)
        for kind, slot, name, data in (("nam", 5, "Test amp", capture), ("cab", 6, "Test cab", cab)):
            (address, head), _ = pedal.banks(kind, slot)
            self.assertEqual((head[0], head[3]), (2, name))
            self.assertEqual(pedal.read(address + files.HEADER, head[1]), data)

    def test_editor_with_the_48_khz_firmware(self):
        run = subprocess.run(["node", str(ROOT / "tests/js/native_editor.mjs")], cwd=ROOT, capture_output=True, text=True, encoding="utf-8")
        self.assertEqual(run.returncode, 0, run.stderr)

    def test_page_modules_share_the_site_version(self):
        version = re.search(r"VERSION = '([^']+)'", (ROOT / "web/app.js").read_text(encoding="utf-8"))[1]
        for path in (ROOT / "web/native.html", *(ROOT / "web/native").glob("*.js")):
            found = re.findall(r"\.(?:js|css)(\?v=[^'\"]*)?['\"]", path.read_text(encoding="utf-8"))
            self.assertLessEqual(set(found), {f"?v={version}"}, path.name)


if __name__ == "__main__":
    unittest.main()
