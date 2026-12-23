"""Guided firmware flash with a verified backup, and a verified return to stock.

    python tools/flash_wizard.py backup  [--out DIR]
    python tools/flash_wizard.py flash   IMAGE [--out DIR] [--yes]
    python tools/flash_wizard.py restore-stock IMAGE [--sha256 HEX] [--out DIR] [--yes]

flash:  1. checks IMAGE offline (gp5tool check), before anything is sent;
        2. reads the pedal's presets, AMP models and IRs twice; both reads must
           hash the same (SHA-256 of the backup without its timestamp), and the
           backup is written to --out with a .sha256 file next to it;
        3. asks you to type yes (or --yes);
        4. flashes every section of IMAGE (gp5tool flash --sections all);
        5. checks the pedal is back and, when it runs Frost again, reads the
           backup a third time and compares it with step 2.
restore-stock: the same, for Valeton's own image. The image must match the
        SHA-256 you give (--sha256, or IMAGE.sha256 next to it) and every section
        must be stock V1.0.6. The pedal cannot send its firmware back, so the
        stock image has to come from Valeton; this tool never reads firmware.

Nothing here changes gp5tool, pedal_files or frost_store; it only calls them.
A backup is restored with: python tools/pedal_files.py restore FILE
"""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
STOCK = 'stock V1.0.6'


class Stop(Exception):
    """A step refused to go on; nothing after it was sent."""


def load_gp5tool(stage=None):
    """gp5tool from --stage/tools, or the OpenGP5 checkout in .deps."""
    for tools in ([Path(stage) / 'tools'] if stage else []) + [ROOT / '.deps/OpenGP5/tools']:
        if (tools / 'gp5tool.py').exists():
            if str(tools) not in sys.path: sys.path.insert(0, str(tools))
            import gp5tool
            return gp5tool, tools.parent
    raise Stop('gp5tool.py not found; pass --stage with a staged build, or fetch .deps/OpenGP5')


def content_hash(text):
    """SHA-256 of a Frost backup's content, ignoring when it was taken."""
    j = json.loads(text)
    if j.get('format') != 'frost-backup': raise Stop('not a Frost backup')
    j.pop('created', None)
    return hashlib.sha256(json.dumps(j, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def sha256_file(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read_twice(open_pedal, store_cls, say):
    """Two full reads of the pedal's storage that must agree. Returns (text, hash)."""
    pedal = open_pedal()
    _, who = pedal.who()
    if who != 'frost': raise Stop('the pedal is not running Frost, so it has no Frost presets to back up')
    if pedal.storage() < 2: raise Stop('this Frost build is too old for a full backup (storage version < 2)')
    store = store_cls(pedal)
    say('Reading presets, AMP models and IRs (1 of 2)…'); first = store.backup()
    say('Reading them again (2 of 2)…'); second = store.backup()
    a, b = content_hash(first), content_hash(second)
    if a != b: raise Stop('the two reads differ (%s… vs %s…); check the USB cable and try again. Nothing was flashed.' % (a[:12], b[:12]))
    return first, a


def save_backup(text, digest, out, now=None):
    stamp = (now or datetime.datetime.now()).strftime('%Y%m%d-%H%M%S')
    out = Path(out); out.mkdir(parents=True, exist_ok=True)
    path, n = out / ('frost-backup-%s.frostbackup' % stamp), 1
    while path.exists() or Path(str(path) + '.sha256').exists():     # never overwrite an earlier backup
        n += 1; path = out / ('frost-backup-%s-%d.frostbackup' % (stamp, n))
    path.write_text(text, encoding='utf-8')
    Path(str(path) + '.sha256').write_text(
        '%s  %s\n# content (without its timestamp): %s\n' % (sha256_file(path), path.name, digest), encoding='utf-8')
    return path


def check_image(gp, blob):
    try:
        return gp.inspect(blob)
    except gp.Problem as e:
        raise Stop(str(e))


def stock_only(gp, sections, lines):
    """Every section is Valeton's V1.0.6, and the image carries the app and the audio firmware."""
    if not lines or any(not l.rstrip().endswith(STOCK) or l.rstrip().endswith('not ' + STOCK) for l in lines):
        raise Stop('this image is not entirely stock V1.0.6:\n' + '\n'.join(lines))
    types = {t for t, _ in sections}
    if not {0x62, 0x63} <= types: raise Stop('this image lacks the app or the audio firmware; use the full Valeton image')


def confirm(ask, yes, what):
    if yes: return
    if ask('%s\nKeep the pedal connected and powered until this finishes. Type yes to start: ' % what).strip().lower() != 'yes':
        raise Stop('Nothing sent.')


def verify(gp, mode, before, open_pedal, store_cls, say, want=None, tries=10, wait=1.0):
    """Report on the pedal after the flash. Returns (ok, message)."""
    if mode not in (gp.MODE_OPEN, gp.MODE_STOCK):
        return False, ('the flash finished but the pedal is %s. Unplug it, wait a few seconds and plug it in again.'
                       % ('still in update mode' if mode == gp.MODE_LOADER else 'not answering yet' if mode is None else 'running firmware that does not answer'))
    if want and mode != want:
        return False, 'the pedal came back running the %s, not the %s' % (mode, want)
    if mode == gp.MODE_STOCK or before is None:
        return True, 'the pedal is back, running the %s' % mode
    last = None
    for _ in range(tries):
        try:
            pedal = open_pedal(); _, who = pedal.who()
            if who == 'frost':
                after = content_hash(store_cls(pedal).backup())
                if after == before: return True, 'the pedal is back on Frost and its presets, AMP models and IRs read the same as the backup'
                return False, 'the pedal is back on Frost, but its storage differs from the backup; restore it with: python tools/pedal_files.py restore FILE'
        except Exception as e:      # still restarting
            last = e
        time.sleep(wait)
    return False, 'the pedal is back but its storage could not be read again (%s); compare it with the backup by hand' % last


def run_flash(gp, blob, out, open_pedal, store_cls, say, ask, yes=False, stock=False, now=None, wait=1.0):
    sections, lines = check_image(gp, blob)
    say('Image is valid:'); [say(l) for l in lines]
    if stock: stock_only(gp, sections, lines)
    chosen = gp.pick(sections, ['all'])
    name, mode = gp.find(gp.MidiPorts())
    if name is None: raise Stop('no GP-5 found on USB')
    before = path = None
    if mode == gp.MODE_OPEN:
        text, before = read_twice(open_pedal, store_cls, say)
        path = save_backup(text, before, out, now)
        say('Backup saved: %s (both reads match, %s…)' % (path, before[:12]))
    else:
        say('The pedal is running the %s, so there is no Frost storage to back up.' % mode)
    confirm(ask, yes, 'Will write: ' + ', '.join(gp.NAMES[t] for t, _ in chosen))
    try:
        mode = gp.flash(gp.MidiPorts(), chosen, say)
    except gp.Problem as e:
        raise Stop('the flash stopped: %s\nThe backup is %s. If the pedal stays dark, run gp5tool status and flash again.' % (e, path or 'not needed'))
    ok, msg = verify(gp, mode, before, open_pedal, store_cls, say, want=gp.MODE_STOCK if stock else None, wait=wait)
    return ok, msg, path


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--stage', type=Path, help='staged build whose tools/ hold gp5tool.py and gp5_link.py')
    sub = p.add_subparsers(dest='cmd', required=True)
    b = sub.add_parser('backup', help='read the pedal twice and save a verified backup')
    f = sub.add_parser('flash', help='check, back up, flash all sections, verify'); f.add_argument('image', type=Path)
    r = sub.add_parser('restore-stock', help="flash Valeton's stock image after checking its SHA-256"); r.add_argument('image', type=Path)
    r.add_argument('--sha256', help='expected SHA-256 of the image (default: IMAGE.sha256 next to it)')
    for s in (b, f, r): s.add_argument('--out', type=Path, default=Path('frost-backups'), help='where backups go (default ./frost-backups)')
    for s in (f, r): s.add_argument('--yes', action='store_true', help='do not ask for confirmation')
    a = p.parse_args(argv)
    say = lambda s: print(s, flush=True)
    try:
        gp, stage = load_gp5tool(a.stage)
        import pedal_files, frost_store
        opener = lambda: pedal_files.open_pedal(stage)
        if a.cmd == 'backup':
            text, digest = read_twice(opener, frost_store.Store, say)
            say('Backup saved: %s (both reads match, %s…)' % (save_backup(text, digest, a.out), digest[:12])); return 0
        if a.cmd == 'restore-stock':
            want = a.sha256
            side = Path(str(a.image) + '.sha256')
            if not want and side.exists(): want = side.read_text(encoding='utf-8').split()[0]
            if not want: raise Stop('give the image SHA-256 with --sha256 or put it in %s' % side.name)
            got = sha256_file(a.image)
            if got.lower() != want.strip().lower(): raise Stop('SHA-256 mismatch: expected %s, got %s. Nothing sent.' % (want, got))
            say('SHA-256 matches: %s' % got)
        ok, msg, _ = run_flash(gp, a.image.read_bytes(), a.out, opener, frost_store.Store, say, input,
                               yes=a.yes, stock=a.cmd == 'restore-stock')
        say(('Done: ' if ok else 'Check: ') + msg)
        return 0 if ok else 2
    except Stop as e:
        say(str(e)); return 1


if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    sys.exit(main())
