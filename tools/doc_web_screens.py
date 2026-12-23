"""Make the website pictures for docs/Website Guide.md (assets/docs/website-*.webp) from the site itself.

The pedal is the controller's own code built for the PC (tools/doc_screens_host.c), filled with made-up
cabinets and presets through the website's store code. A small local server serves web/ and answers the site's
requests from that simulated pedal; headless Chrome (or Edge) opens the site with a stand-in Web MIDI port that sends
them there, and tools/doc_web_screens.mjs drives each page and saves the pictures. No real pedal is used and no
real capture names appear. Needs a C compiler (tools/host.py), Node.js 22 or newer and Chrome or Edge.

    python tools/doc_web_screens.py [--out DIR] [--browser PATH]
"""
import argparse
import ctypes as ct
import json
import os
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'tools'), str(ROOT / 'tests')]
from host import build   # noqa: E402
from test_ir_files import wav   # noqa: E402

# made-up names only (never a real capture): the captures hold no sound; the IR block plays the built-in cab
CAPTURES = ['CLEAN CAPTURE', 'BRITISH CRUNCH', 'LEAD CHANNEL', 'BASS TUBE DI']
CABINETS = ['GREENBACK 412', 'OPEN BACK 112', 'V30 212']
PRESETS = ['GLASSY CLEAN', 'EDGE OF BREAKUP', 'CRUNCH RHYTHM', 'SOLO LEAD']
# SQUASH COMP, GOLD HORSE, NAM (with its cab), EQ, TAPE ECHO, SPACE REVERB
CHAIN = [29, 11, 33, 2, 42, 19]


def browser_path(given):
    for p in [given, os.environ.get('CHROME'), shutil.which('chrome'), shutil.which('google-chrome'), shutil.which('msedge'),
              r'C:\Program Files\Google\Chrome\Application\chrome.exe', r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe',
              '/usr/bin/google-chrome', '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome']:
        if p and Path(p).exists():
            return p
    raise SystemExit('Chrome or Edge not found; pass --browser PATH')


class Pedal:
    """The simulated pedal, one request at a time; a thread keeps its clock and DSP running in real time."""
    def __init__(self):
        lib = ROOT / ('build/doc_web_screens.dll' if os.name == 'nt' else 'build/doc_web_screens.so')
        c = self.c = ct.CDLL(str(build(lib, ROOT / 'tools/doc_screens_host.c', includes=[ROOT / 'tests/stubs'])))
        c.ge_host.argtypes = [ct.POINTER(ct.c_uint8), ct.c_uint, ct.POINTER(ct.c_uint8)]
        c.ge_dsp_percent.argtypes = [ct.c_uint]
        self.lock = threading.Lock()
        self.running = False

    def host(self, q):
        a = (ct.c_uint8 * len(q))(*q); o = (ct.c_uint8 * 100)(); n = self.c.ge_host(a, len(q), o)
        return bytes(o[:n]) if n else None

    def settle(self):
        stable = 0
        for _ in range(600):
            self.c.ge_pump(1); self.c.ge_tick_draw()
            stable = stable + 1 if self.c.ge_ready() else 0
            if stable >= 6:
                return

    def js(self, *ops):   # the website's store code (tests/js/store_proxy.mjs) talking to the simulated pedal
        p = subprocess.Popen(['node', str(ROOT / 'tests/js/store_proxy.mjs'), json.dumps(ops)], stdin=subprocess.PIPE,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        while True:
            line = p.stdout.readline()
            if not line:
                raise SystemExit('store proxy ended early: ' + p.stderr.read())
            m = json.loads(line)
            if 'done' in m:
                p.stdin.close(); p.wait(10); self.c.ge_advance(2500); self.settle(); return m['done']
            r = self.host(bytes.fromhex(m['q'])); p.stdin.write(json.dumps({'r': r.hex() if r is not None else None}) + '\n'); p.stdin.flush()

    def fill(self, work):
        c = self.c
        c.ge_init(); self.settle()
        source = work / 'cabinet.wav'; source.write_bytes(wav())
        for i, name in enumerate(CABINETS):
            record = json.loads(subprocess.check_output(['node', str(ROOT / 'tests/js/ir_convert.mjs'), str(source), name], text=True))['record']
            path = work / f'cabinet{i}.fir'; path.write_bytes(bytes.fromhex(record))
            assert self.js(['irPut', i, str(path)]), name    # store IR slot i is CAB i+1 (CAB 00 is built in)
        for i, name in enumerate(CAPTURES, 1):
            self.js(['nativePut', i, name, 4448]); c.ge_plant_native(0, i, name.encode())
        for s, t in reversed([*enumerate(CHAIN)]):   # last first: the starting chain has an IR block, which cannot sit beside a NAM
            self.host(bytes([0x7e, 0x17, s, t])); self.settle()
        for s in range(len(CHAIN)):
            self.host(bytes([0x7e, 0x16, s, 0 if s == 1 else 1])); self.settle()   # all on but the drive
        self.host(bytes([0x7e, 0x15, CHAIN.index(33), 0, 1, 0])); self.settle()   # MODEL 01
        for i, name in enumerate(PRESETS):
            for _ in range(50):   # a save waits while the pedal still loads a cabinet
                if c.ge_flash_save(i):
                    break
                c.ge_pump(25)
            else:
                raise SystemExit('preset save refused')
            self.settle(); self.js(['rename', i, name])
        assert [v['name'] for v in self.js(['presets'])[0].values()] == PRESETS
        c.ge_flash_load(0); self.settle()
        for _ in range(2):
            c.ge_dsp_percent(42); c.ge_pump(130)

    def run(self):
        self.running = True
        def tick():
            while self.running:
                with self.lock:
                    self.c.ge_pump(1); self.c.ge_tick_draw()
                time.sleep(0.02)
        threading.Thread(target=tick, daemon=True).start()

    def ask(self, q):
        with self.lock:
            return self.host(q)


def serve(pedal):
    class Handler(SimpleHTTPRequestHandler):
        def __init__(self, *a, **k):
            super().__init__(*a, directory=str(ROOT), **k)

        def log_message(self, *a):
            pass

        def end_headers(self):
            self.send_header('Cache-Control', 'no-store'); super().end_headers()

        def do_POST(self):
            if self.path != '/q':
                self.send_error(404); return
            q = bytes.fromhex(self.rfile.read(int(self.headers['Content-Length'])).decode())
            r = pedal.ask(q); body = json.dumps({'r': r.hex() if r is not None else None}).encode()
            self.send_response(200); self.send_header('Content-Type', 'application/json'); self.send_header('Content-Length', str(len(body)))
            self.end_headers(); self.wfile.write(body)
    server = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--out', type=Path, default=ROOT / 'assets' / 'docs')
    ap.add_argument('--browser')
    a = ap.parse_args()
    exe = browser_path(a.browser)
    a.out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='frost-docweb-') as tmp:
        work = Path(tmp)
        pedal = Pedal(); pedal.fill(work); pedal.run()
        server = serve(pedal); site = f'http://127.0.0.1:{server.server_address[1]}'
        port = 9300 + os.getpid() % 500
        chrome = subprocess.Popen([exe, '--headless=new', f'--remote-debugging-port={port}', f'--user-data-dir={work / "profile"}',
                                   '--no-first-run', '--no-default-browser-check', '--hide-scrollbars', '--force-color-profile=srgb',
                                   '--lang=en-US', '--disable-extensions', 'about:blank'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            devtools = f'http://127.0.0.1:{port}'
            for _ in range(100):
                try:
                    urllib.request.urlopen(devtools + '/json/version', timeout=1).read(); break
                except OSError:
                    time.sleep(0.1)
            subprocess.run(['node', str(ROOT / 'tools/doc_web_screens.mjs'), devtools, site, str(a.out)], check=True)
        finally:
            pedal.running = False; chrome.terminate(); server.shutdown()
            try:
                chrome.wait(10)
            except subprocess.TimeoutExpired:
                chrome.kill()


if __name__ == '__main__':
    main()
