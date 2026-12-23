"""Build (tools/build_native_frost.py) and package beta/release firmware locally. Never flashes or publishes."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

sys.dont_write_bytecode = True
from version import build_version

ROOT = Path(__file__).resolve().parents[1]
CAB = ROOT / 'assets/cabinet/cookie-monster-512-48k.cab'
CAB_SHA = '2fd3a99b6688c038c72dba7d52f7da2941b11fa3423538adc8091303449795bf'   # the built-in cabinet, "Cookie Monster" (CC0)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def linux_run(args):
    """Use Linux compilers through WSL on Windows; preserve argument boundaries."""
    if os.name == 'nt':
        converted = []
        for arg in args:
            if isinstance(arg, Path):
                arg = subprocess.check_output(['wsl', '--exec', 'wslpath', '-a', '-u', str(arg.resolve())], text=True).strip()
            converted.append(str(arg))
        args = ['wsl', '--exec', 'env', 'PYTHONDONTWRITEBYTECODE=1', *converted]
    subprocess.run([str(arg) for arg in args], check=True, cwd=ROOT)


def zip_tree(folder, target):
    with zipfile.ZipFile(target, 'w', zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(folder.rglob('*')):
            if path.is_file():
                archive.write(path, path.relative_to(folder).as_posix())
    with zipfile.ZipFile(target) as archive:
        if archive.testzip() is not None:
            raise ValueError('ZIP verification failed: ' + str(target))


def package(stage, out, channel, beta_number=1, notes=None):
    """Validate provenance and browser installation before making a release bundle."""
    version = build_version(ROOT, channel, beta_number)
    info = json.loads((stage / 'frost-input.json').read_text(encoding='utf-8'))
    if info['release_version'] != version or info.get('channel') != channel:
        raise ValueError('Stage version/channel does not match the requested build')
    if not info.get('media') or info.get('hard_muted') or not info.get('ir_link'):
        raise ValueError('Packaging requires audio-capable USB audio/BLE and IR-link firmware')
    for group, base in (('inputs', ROOT), ('staging_tools', ROOT / 'tools')):
        for name, digest in info[group].items():
            if name.startswith('firmware/native_link/'):   # made by build_native_frost.py from the pinned NAM Loader
                continue
            if sha(base / name) != digest:
                raise ValueError('Stage/source mismatch: ' + name)
    if out.exists():
        raise FileExistsError('Output exists; use a new version or beta number: ' + str(out))
    # Work externally. A failed image/manifest check leaves no release folder.
    packaging = Path(tempfile.mkdtemp(prefix='package-', dir=stage.parent))
    bundle = packaging / 'bundle'
    bundle.mkdir()
    name = f'Frost_GP5_{version}.bin'
    shutil.copy2(stage / 'build/GP5_Frost_line_test.bin', bundle / name)
    digest = sha(bundle / name)
    sums = bundle / 'SHA256SUMS.txt'
    sums.write_text(f'{digest}  {name}\n', encoding='utf-8', newline='\n')
    subprocess.run(['node', str(ROOT / 'tools/prepare_pages.mjs'), '--out', str(bundle / 'web'),
                    '--firmware', str(bundle / name), '--checksums', str(sums), '--version', version], check=True)
    # Exercise every firmware section through the simulated browser flasher.
    transfer = subprocess.check_output(['node', str(ROOT / 'tests/js/flasher_frost.mjs'), str(bundle / name)], text=True)
    result = json.loads(transfer.strip().splitlines()[-1])
    if result['mode'] != 'open firmware' or not result['sections'] or not all(row['same'] for row in result['sections']):
        raise ValueError('Simulated browser firmware transfer failed')
    text = notes.read_text(encoding='utf-8') if notes else (
        f'# Frost {version}\n\nBuild channel: {channel}.\n\n'
        'Built locally; not flashed or published. Hardware/audio qualification is pending.\n'
        'Review and complete these notes with changes and physical validation before publication.\n')
    (bundle / 'RELEASE_NOTES.md').write_text(text, encoding='utf-8', newline='\n')
    testers = packaging / 'testers'
    testers.mkdir()
    for filename in (name, 'SHA256SUMS.txt', 'RELEASE_NOTES.md'):
        shutil.copy2(bundle / filename, testers / filename)
    for filename in ('README.md', 'CONTRIBUTING.md', 'LICENSE', 'THIRD_PARTY_NOTICES.md'):
        shutil.copy2(ROOT / filename, testers / filename)
    shutil.copytree(ROOT / 'docs', testers / 'docs')
    for folder in ('branding', 'docs'):
        shutil.copytree(ROOT / 'assets' / folder, testers / 'assets' / folder)
    zip_tree(testers, bundle / f'Frost_GP5_{version}.zip')
    zip_tree(bundle / 'web', bundle / f'Frost_Website_{version}.zip')
    shutil.copy2(stage / 'frost-input.json', bundle / 'build-input.json')
    revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    dirty = bool(subprocess.check_output(['git', 'status', '--porcelain'], cwd=ROOT, text=True).strip())
    files = {p.relative_to(bundle).as_posix(): sha(p) for p in sorted(bundle.rglob('*')) if p.is_file() and p != sums}
    manifest = dict(version=version, display=version.upper(), channel=channel, tag='v' + version,
                    prerelease=channel == 'beta', firmware=name, firmware_sha256=digest,
                    firmware_bytes=(bundle / name).stat().st_size, profile='USB_Audio_BLE',
                    qualification='pending-hardware-qualification', flashed=False, published=False,
                    packaging_tools={name: sha(ROOT / 'tools' / name) for name in ('build.py', 'version.py', 'prepare_pages.mjs')},
                    git_commit=revision, source_dirty=dirty,
                    built_at=datetime.datetime.now(datetime.timezone.utc).isoformat(), files=files)
    (bundle / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8', newline='\n')
    # Cover every delivered file, including both ZIPs, provenance and manifest.
    sums.write_text(''.join(f'{sha(p)}  {p.relative_to(bundle).as_posix()}\n'
                           for p in sorted(bundle.rglob('*')) if p.is_file() and p != sums), encoding='utf-8', newline='\n')
    out.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(bundle, out)
    return manifest


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('channel', choices=('beta', 'release'))
    parser.add_argument('--beta-number', type=int, default=1, help='Beta suffix number (default: 1)')
    parser.add_argument('--work', type=Path, default=Path(os.environ.get('FROST_WORK', ROOT.parent / 'local-build')))
    parser.add_argument('--platform', type=Path)
    parser.add_argument('--media-platform', type=Path)
    parser.add_argument('--toolchains', type=Path)
    parser.add_argument('--cab', type=Path, help='Built-in cabinet, a 512-tap 48 kHz CAB1 file (default: assets/cabinet/cookie-monster-512-48k.cab)')
    parser.add_argument('--notes', type=Path, help='Optional release notes to include verbatim')
    args = parser.parse_args(argv)
    version = build_version(ROOT, args.channel, args.beta_number)
    out = ROOT / 'build' / ('frost-' + version)
    if out.exists():
        parser.error('Output already exists; change the version/beta number or archive it: ' + str(out))
    if not shutil.which('node'):
        parser.error('Node.js 22 or newer is required on the terminal PATH')
    node_major = int(subprocess.check_output(['node', '--version'], text=True).strip().lstrip('v').split('.')[0])
    if node_major < 22:
        parser.error('Node.js 22 or newer is required')
    work = args.work.resolve()
    if work.is_relative_to(ROOT) or ROOT.is_relative_to(work):
        parser.error('--work must be outside the source repository and its parents')
    if args.notes and not args.notes.is_file():
        parser.error('--notes file does not exist')
    work.mkdir(parents=True, exist_ok=True)
    platform = (args.platform or (ROOT / '.deps/OpenGP5' if (ROOT / '.deps/OpenGP5').exists() else work / 'OpenGP5')).resolve()
    media = (args.media_platform or work / 'OpenGP5Media').resolve()
    tools = (args.toolchains or work / 'toolchains').resolve()
    cab = (args.cab or CAB).resolve()
    for component, path in (('platform', platform), ('media', media)):
        if not path.exists():
            linux_run(['python3', ROOT / 'tools/fetch_platform.py', '--component', component, '--destination', path])
    if not (tools / 'arm/bin/arm-none-eabi-gcc').exists() or not (tools / 'andes/v3s/nds32le-elf-mculib-v3s/bin/nds32le-elf-gcc').exists():
        archives = work / 'compiler-archives'
        linux_run(['python3', ROOT / 'tools/fetch_pinned_toolchains.py', '--output', archives])
        linux_run(['bash', ROOT / 'tools/setup_toolchains.sh', archives, tools])
    if not cab.is_file():
        parser.error('Cabinet file not found: ' + str(cab))
    if not args.cab and sha(cab) != CAB_SHA:
        raise ValueError('Built-in cabinet checksum mismatch')
    job = Path(tempfile.mkdtemp(prefix=f'frost-{version}-', dir=work))
    build = job / 'build'
    stage = build / 'stage'
    print(f'Building {version}; work and audit files: {job}', flush=True)
    linux_run(['python3', ROOT / 'tools/build_native_frost.py', '--work', build, '--toolchains', tools,
               '--platform', platform, '--media-platform', media, '--cab', cab,
               '--channel', args.channel, '--beta-number', str(args.beta_number)])
    package(stage, out, args.channel, args.beta_number, args.notes)
    print(f'Release files: {out}\nExternal build/audit stage: {stage}\nNo device was flashed and nothing was published.')


if __name__ == '__main__':
    os.environ['PYTHONDONTWRITEBYTECODE'] = '1'
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        print(f'Build failed: {error}', file=sys.stderr)
        sys.exit(1)
