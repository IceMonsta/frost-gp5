<p align="center"><img src="../assets/branding/frost_logo.webp" alt="GP-5 Frost" width="340"></p>

# Build Firmware

This guide builds Frost from source without accessing a pedal. Run commands
from the repository root. Compilers, build stages and audit files stay in an
external work directory. Finished release bundles go into `build/frost-<version>/`
(ignored by Git).

## Quick build: beta or release

Edit only `FROST_VERSION` in `firmware/version.h` to set the base `X.Y.Z`
version. The pedal display, embedded firmware identity, filenames and generated
website manifest are derived from it. No guide or website version needs editing.
The website's JavaScript cache version is independent of firmware releases.

A fork or test build can say which image it is on the pedal: set
`FROST_BUILD_TAG` (1 to 6 uppercase letters or digits) before staging, for
example `FROST_BUILD_TAG=F1216` for a 16 December image. GLOBAL SETTINGS >
SYSTEM > VERSION then shows `0.3.0-F1216`; `FROST_VERSION`, the filenames and
the manifest keep the base version. A tagged display must fit 12 characters.

After installing the Linux/WSL prerequisites in section 1 and Node.js 22+ on
this terminal's PATH, run either command from Frost/ (PowerShell or Linux):

```sh
python tools/build.py beta
python tools/build.py release
```

Beta appends `-beta.1`; use `python tools/build.py beta --beta-number 2` for
another beta of the same base version. Release uses the base version unchanged.
On Windows the helper invokes the Linux compilers through WSL automatically.
The first run fetches missing pinned platform checkouts, verified compiler
archives and the public cabinet; it needs internet access. Later builds reuse
these dependencies. Defaults live in `../local-build/`; `--work` or `FROST_WORK`
can select another external directory. `--platform`, `--media-platform`,
`--toolchains` and `--cab-ir` can reuse existing dependencies.

Each command builds the same complete audio-capable USB audio/BLE profile,
checks the firmware container and verifies browser identity/checksum and
simulated transfer of every section. No physical pedal is accessed.

The output folder contains:

- `Frost_GP5_<version>.bin`: firmware to attach to a release.
- `Frost_GP5_<version>.zip`: the same firmware, seven guides, public images,
  notices, release notes and firmware checksum for testers/users.
- `web/` and `Frost_Website_<version>.zip`: the static site with that verified
  firmware and its generated download manifest.
- `SHA256SUMS.txt`: checksums for all delivered files, including both ZIPs.
- `manifest.json`: version, channel, tag, Git revision, dirty-source status,
  firmware identity and packaged file hashes.
- `build-input.json`: exact staged source/tool hashes and build settings.
- `RELEASE_NOTES.md`: supplied with `--notes /path/to/notes.md`, or a generated
  draft to complete before publication.

Existing output folders are never overwritten. Archive an earlier build or use
a new version/beta number. The external stage path is printed for ELF/memory
inspection. Beta/release chooses the version suffix and publication metadata;
a release build still needs physical qualification and reviewed release notes.
Building never flashes, publishes or deploys.

The sections below document dependency setup and the underlying manual commands.

## 1. Supported build environment

Firmware compilation needs **Linux x86_64**. On Windows, use Ubuntu through
WSL2. The NDS32 compiler is a 32-bit Linux executable, so its compatibility
runtime is required. Native Windows Python can run host tests and USB-MIDI
tools, but does not replace the Linux firmware compilers. A native macOS or
ARM Linux target build is not provided by this toolchain setup.

Install prerequisites in Ubuntu:

```sh
sudo apt update
sudo apt install -y git python3 python3-venv python3-pip clang cmake \
  build-essential tar xz-utils curl ca-certificates libc6-i386
```

For browser tests, use Node.js 22 or newer (installation commands below).
The website is static JavaScript and needs no npm installation or bundling.

If starting on Windows, install WSL/Ubuntu with `wsl --install -d Ubuntu`
from an administrator terminal, restart if prompted, and run the remaining
Linux commands inside Ubuntu. Keep shell scripts with LF line endings; the
repository's `.gitattributes` specifies this.

## 2. Get the source and create a work directory

Download/clone this repository, open its root directory, then create a
separate work folder. The commands below do not require a particular GitHub
owner or repository name.

```sh
export FROST_WORK="$(cd .. && pwd)/frost-work"
mkdir -p "$FROST_WORK"
python3 -m venv "$FROST_WORK/venv"
. "$FROST_WORK/venv/bin/activate"
python -m pip install --upgrade pip
```

`FROST_WORK` must be outside this source repository. The first two commands
can be adapted to an existing external directory.

Install the verified Node.js 22 release into that work directory if you do
not already have a suitable Node version. These are official binaries from
the [Node.js download site](https://nodejs.org/en/download):

```sh
mkdir -p "$FROST_WORK/node"
curl -fL https://nodejs.org/dist/v22.23.5/node-v22.23.5-linux-x64.tar.xz \
  -o "$FROST_WORK/node-v22.23.5-linux-x64.tar.xz"
curl -fL https://nodejs.org/dist/v22.23.5/SHASUMS256.txt \
  -o "$FROST_WORK/node-SHASUMS256.txt"
(cd "$FROST_WORK" && sha256sum --check --ignore-missing node-SHASUMS256.txt)
tar -xJf "$FROST_WORK/node-v22.23.5-linux-x64.tar.xz" \
  -C "$FROST_WORK/node" --strip-components=1
export PATH="$FROST_WORK/node/bin:$PATH"
node --version
```

## 3. Fetch the pinned platform

```sh
python tools/fetch_platform.py --destination "$FROST_WORK/OpenGP5"
python tools/fetch_platform.py --component media --destination "$FROST_WORK/OpenGP5Media"
```

The commit and repository URL come from `dependencies.lock.json`. Do not
replace the platform with an arbitrary latest checkout: Frost's staging
patches target the locked source. The helper refuses to overwrite an existing
platform directory. Reuse a previously fetched matching checkout when present.

## 4. Download and install both compilers

```sh
python tools/fetch_pinned_toolchains.py --output "$FROST_WORK/compiler-archives"
bash tools/setup_toolchains.sh "$FROST_WORK/compiler-archives" "$FROST_WORK/toolchains"
```

The download tool verifies SHA-256 values before extraction. The setup script
installs Arm GNU 14.2.Rel1 for the DSP and Andes NDS32 v3s for the controller.
Do not commit either compiler or its archive to this repository.

## 5. Run host checks

```sh
CC=clang PYTHONDONTWRITEBYTECODE=1 python -m unittest discover -s tests -v
cmake -S . -B "$FROST_WORK/host" -DCMAKE_C_COMPILER=clang
cmake --build "$FROST_WORK/host" --parallel 2
```

Host tests compile native fixtures; some require Node.js. Optional checks
that need historical firmware images are skipped in a clean checkout.
These checks do not measure the physical pedal's timing or audio quality.
Some fixtures write into `build/`; archive that output after testing:

```sh
python tools/clean_build.py --archive "$FROST_WORK/host-test-output"
```

Use a fresh archive destination for each run. Set `CC` to your compiler path
if automatic discovery fails. On Windows, native Python can use Clang from
Visual Studio's LLVM tools for these checks.

### Native NAM reference build

The experimental 48 kHz baseline builds the pinned OpenGP5 NAM-Loader for
the GP-5. It uses NAM-Loader's own controls and capture/cabinet storage. Use
it to compare native A2-Lite and controller cabinet processing while developing
the Frost profile. The regular Frost build still uses converted FCM models.

From the Frost repository in Linux or WSL, with the toolchains from section 4:

```sh
python3 -B tools/build_native_nam_baseline.py \
  --work "$FROST_WORK/native-nam-reference" --toolchains "$FROST_WORK/toolchains"
```

Use a fresh work directory. The tool checks the GP-5 container and retains the
image, both ELFs, section listings and build identity in that directory. This
command does not access a pedal.

### Experimental Frost native NAM image

The four-block analog profile runs ten mono blocks at 48 kHz: NG, WAH, CMP, DRV,
NAM, CAB, EQ, CHO, DLY and REV, in that order until you move one. NAM is an A2-Lite capture and CAB a
512-tap controller cabinet. It sends model input, residuals and partial output in
a 208-word early SPI frame with 20-bit block packing. Turn PARA to select a block,
press to open it, and use the footswitch to bypass the selected block. NAM and
CAB stay together and turn through OFF, the built-in file and your stored files by name. An effect
opens a page: turn to a setting, press to change it, press again when done, and
leave with BACK or by holding PARA. POSITION, under the settings, moves the
effect: press, turn it to its new place, press again. Holding PARA instead leaves
it where it was. The sound is gone for about 40 ms and old echoes end. A quickly turned knob moves five steps at a
time. A block that is on has a bar under its name. Files, on/off values,
settings and the order are saved two seconds after the last change. Before that first save, NAM
and CAB start on and the effects off.

The DSP runs the first two of the 23 model layers and the controller the rest.
The controller's per-block audio code runs from RAM as one block (`HOT_CODE` in the
build tool), so changes to the screen or menus do not move its load. Add a function
there when the audio interrupt starts to use it.
A new capture is checked, sent to the DSP over the audio link and heard after
about 0.2 seconds of silence. Damaged files and models of another shape are
refused, and the sound before them plays on.

The effects run on the DSP and are retuned for 48 kHz. Each can go before the model
or after the cabinet. The order travels with the settings as one word
(`firmware/native_nam/order.h`). Computers read values 5 to 14 for the block at each
place (0 NG, 1 WAH, 2 CMP, 3 DRV, 4 NAM, 5 CAB, 6 EQ, 7 CHO, 8 DLY, 9 REV) and set
one to move a block there; a place between NAM and CAB is refused.

| Block | Frost effect | Settings and defaults |
| --- | --- | --- |
| NG | GATE | THRESH -80 to -20 dB of full scale (-60) |
| WAH | ENVWAH, MODE UP, MIX 100 | SENS, MANUAL 0 to 100 (50, 25), DECAY 10 to 1000 ms (250) |
| CMP | SQUASH | SENS, OUTPUT 0 to 100 (50) |
| DRV | SCREAM, MODEL CLASSIC | DRIVE, TONE, LEVEL 0 to 100 (50) |
| EQ | EQ | LOW, MID, HIGH -12 to +12 dB (-2, +3, +2) |
| CHO | CHORUS | RATE 0.05 to 5 Hz (0.80), DEPTH 0 to 100 (50), MIX 0 to 100 (30) |
| DLY | DIGI | TIME 15 to 800 ms (320), F.BACK 0 to 100 (30), E.LEVEL 0 to 100 (50) |
| REV | REVERB STD | DECAY 0 to 95 (90), DAMP 0 to 100 (50), MIX 0 to 100 (40) |

The controller turns settings into DSP coefficients (`nds32/settings.c`) and sends
them with a hash in every return frame, so a damaged frame cannot leave old
settings behind. The DSP glides to new values over about 0.2 seconds. Computers can
read and set them with platform commands `7E 11` and `7E 10` from value 16.

WAH with SENS 0 stays at the MANUAL position.

A bypassed effect fades out, clears its state and stops using DSP time. DSP
commands `0x7F71` (delay, reverb, all effects after the cabinet) and `0x7F73` (gate,
drive, EQ, chorus, wah, compressor, everything before the model) report worst cycle counts since the
last read. A new effect takes the next free bit in `firmware/native_nam/stages.h`;
saved choices store these bits. New settings go at the end of the list in
`firmware/native_nam/nds32/settings.h`, because saved choices keep that order.

The image is a 48 kHz, 16-bit stereo USB audio device: the computer records the
finished sound and plays into the outputs. Playback takes words 200 to 263 of the
link's return. The recording takes 32 words behind the 208-word frame, because
both sides of the output are equal, so an exchange is 264 words long. The pedal
also advertises Bluetooth MIDI as "Frost", with regular Frost's radio changes from
`tools/media_compat.py`. On MIDI channel 1, over USB or Bluetooth, CC 1 to 9
switch a block of the chain and CC 10 to 99 set a knob: 10 times the block plus
the setting, counted from 0. Blocks count in the list's order above and keep their
numbers when moved. REV has no CC yet.

Use a NAM-Loader `.a2r` export and a 512-tap, 48 kHz `CAB1` file from the
pinned NAM-Loader conversion tools. Keep the generated assets outside Frost.

```sh
python3 -B tools/build_native_nam.py \
  --work "$FROST_WORK/frost-native-48k" --toolchains "$FROST_WORK/toolchains" \
  --capture "$FROST_WORK/capture.a2r" --cab "$FROST_WORK/cab-512-48k.cab"
```

The tool verifies the host audio route and tagged link using a native C
compiler, then builds and checks both target images. It writes the experimental
`GP-5_Frost_Native_NAM_48k.bin` and build evidence to the work directory.
The profile is separate from the release build. Device timing and sound require
a separate pedal trial.

`tools/native_nam_files.py` manages 30 captures and 20 cabs over USB. It needs
`mido`, `python-rtmidi` and the pinned platform's `tools` directory on
`PYTHONPATH`. With `--nam-loader` it also converts A2 `.nam` files and `.wav`
cabinets, which needs `numpy` and `soundfile`, and `scipy` for a `.wav` that is
not at 48 kHz:

```sh
python tools/native_nam_files.py list
python tools/native_nam_files.py add nam 1 "$FROST_WORK/my-amp.nam" --nam-loader "$FROST_WORK/frost-native-48k/nam-loader"
python tools/native_nam_files.py select nam 1
```

The website's `native.html` does the same in Chrome or Edge without extra tools.
See [Website Guide](Website%20Guide.md#experimental-native-nam-page).

Files live at `0x060000-0x101FFF` in the controller flash, which regular Frost
does not use. The flash driver of this image refuses every other address, so
Frost and Valeton presets stay as they are. Each slot has two copies, and a new
file replaces the older one. Sound may drop out during a write. Installing
Valeton's firmware overwrites these files.

### Experimental Frost with native NAM

This build is regular Frost at 48 kHz, with its screens and nine slots, and
native A2-Lite in place of the converted NAM block. A chain takes one NAM or one
IR block. The NAM block plays the built-in capture and cab, or those stored by
`tools/native_nam_files.py` while the image above was installed. The picker holds
the effects retuned for 48 kHz: SCREAM, DELAY, SPACE, MONO REVERB, CHORUS,
ENVWAH, SQUASH, GATE and EQ. The pedal refuses chains over the DSP limit; about
four light effects fit next to the NAM. New blocks start off, as in regular Frost.

The image writes nothing to the pedal's storage. Presets are off, and changes and
settings last until the power goes. The website editor is not adapted to it.

```sh
python3 -B tools/build_native_frost.py \
  --work "$FROST_WORK/frost-merged-48k" --toolchains "$FROST_WORK/toolchains" \
  --platform "$FROST_WORK/OpenGP5" --media-platform "$FROST_WORK/OpenGP5Media" \
  --capture "$FROST_WORK/capture.a2r" --cab "$FROST_WORK/cab-512-48k.cab"
```

It needs Clang and takes the same capture and cab files as the image above. The
tool runs both processors' link code and the screens on the computer, then writes
`GP-5_Frost_Merged_48k.bin` to the work directory. It never accesses a pedal.
Differences from regular Frost are behind `FROST_NATIVE_48K`; whole files that
replace regular ones are in `firmware/native_frost/`. Regular builds use neither.

## 6. Build the release firmware with USB audio and BLE MIDI

This profile uses the pedal input and enables audio output. It includes the
controller IR link, factory preset initialization, USB audio and BLE MIDI.
This is the single distributed firmware configuration. It needs a built-in
cabinet: release images embed the CC0 "Cookie Monster" cabinet (see
THIRD_PARTY_NOTICES.md), attached to the
[v0.1.1 release](https://github.com/freelender/frost-gp5/releases/tag/v0.1.1)
as `01-cookie-monster.wav`. Download it into the work directory and check it:

```sh
curl -fL https://github.com/freelender/frost-gp5/releases/download/v0.1.1/01-cookie-monster.wav \
  -o "$FROST_WORK/01-cookie-monster.wav"
echo "48b4e8dc8bde8595f8b8153128e99debd981c30b2b7a427e8bf8f3db0a84f49f  $FROST_WORK/01-cookie-monster.wav" \
  | sha256sum --check
```

Then stage and build:

```sh
python tools/prepare_gp5.py \
  --platform "$FROST_WORK/OpenGP5" \
  --media-platform "$FROST_WORK/OpenGP5Media" \
  --stage "$FROST_WORK/gp5-release" \
  --audio-input adc --audio-output line-test \
  --control-scheduler --large-code --xflash --overlays \
  --reverb-int16 --dsp-usage --ir-link \
  --cab-ir "$FROST_WORK/01-cookie-monster.wav" --cab-ir-taps 512
bash tools/build_gp5.sh "$FROST_WORK/gp5-release" "$FROST_WORK/toolchains"
```

Output: `$FROST_WORK/gp5-release/build/GP5_Frost_line_test.bin`.
Despite its development filename, this is the audio-capable profile.
Use the full options shown above: the historical bare-default diagnostic
configuration does not fit the current complete effect library in flash.
Do not enlarge memory regions to bypass a linker overflow.

With this cabinet the DSP and DSP-data sections match the release byte for
byte. Leave out `--cab-ir` and the build falls back to the synthetic diagnostic
FIR in `tests/fixtures/diagnostic_ir.h`. That FIR is stored as 512 floats
(2 KB) instead of 512 16-bit coefficients (1 KB), and the DSP link then fails
with `region FLASH overflowed`. To bake your own cabinet instead, pass its WAV
the same way:

```sh
--cab-ir /absolute/path/outside/repository/cabinet.wav --cab-ir-taps 512
```

A different cabinet changes only the cabinet table and its scale in the DSP
section. The 512-tap option requires the compact-reverb profile shown above.
Use only assets you are entitled to use/share. No private capture, cabinet, generated
model bank or proprietary stock firmware is needed for a source build.

Each stage directory must be new. Staging copies the locked platform and
applies Frost adaptations to that copy; it does not patch your source checkout
or flash the pedal.

For the controller delay and tuner experiment, add `--controller-delay` to the
full USB audio and IR-link build. This moves MONO DELAY, DIGITAL DELAY, BUCKET
BRIGADE DELAY, TAPE ECHO, PING PONG DELAY, DUAL ECHO, PITCH DELAY and all other
effects that use Frost's shared delay workspace to the controller. The tuner
borrows the same memory while the DSP mutes and suspends the chain. Exiting
the tuner resets effect histories before the chain fades back in.

A route can use one delay-workspace effect with one cabinet IR. The SPI link
adds 128 samples (2.90 ms) to controller-processed audio. MONO DELAY and
additive delay models keep their dry signal on the DSP. Models whose dry and
processed signals are mixed in the kernel return them together, so their
combined output has the link latency while active. Peak controller load and
the audio behavior of these routes still need pedal measurements.

## 7. Check and identify the output

```sh
python "$FROST_WORK/gp5-release/tools/gp5tool.py" check \
  "$FROST_WORK/gp5-release/build/GP5_Frost_line_test.bin"
sha256sum "$FROST_WORK/gp5-release/build/GP5_Frost_line_test.bin"
```

The build script also checks the package and prints DSP/controller sizes.
Review failures instead of ignoring memory overflows. Keep the stage's
`frost-input.json` and `build/audit/dsp.elf` alongside the image outside source.
The playable image contains DSP, DSP-data and controller app sections; it
does not replace user asset/preset storage.

The chain length is `FROST_SLOT_COUNT` in `engine/metadata.h` (9), and
`FROST_PARAMETERS` is 10. `tools/slot_layout.py` mirrors the wire and storage layouts.

Current storage version **4** uses `psx-0..psx-6`, nine 436-byte preset records
per file (60 presets total). Record version 3 keeps the name and order header,
a CTL u16 at 30, nine 44-byte slots (type, enabled, bypass, count, ten float32
values), two IR references at 428, and a CRC32 at 432. There are still 42
custom cabinet slots. AMP, cabinet and global settings formats are unchanged.

On first boot the firmware converts six-slot `pst-*` and eight-parameter
nine-slot `psn-*` presets before loading them. New parameter values use the
effect's defaults. Each source group is erased only after all of its presets
have durable replacements; a restart resumes completed groups. Downgrading
requires restoring an older backup; old firmware cannot read `psx-*` records.
The website and Python tools read all three record versions and convert for
the connected pedal. A preset using more than eight parameters is refused
when importing into older firmware.

Preset transfer body versions 1, 2 and 3 remain readable. Version 6 holds ten
parameters per slot (seven extension words per slot after the full IR body),
and version 7 is its compact form without IR samples. With nine slots these
are 1155 and 131 words. Quick recalls still cap the link payload at 400 bytes
and fall back to compact transfer when a preset will not fit.

EQ-9 uses effect ID 31 with nine gain bands at 62.5 Hz, 125 Hz, 250 Hz,
500 Hz, 1 kHz, 2 kHz, 4 kHz, 8 kHz and 16 kHz, followed by LEVEL as
control 10. Each control spans −15 to +15 dB.

The DIGI/TAPE delay line holds 800 ms (PING 400 ms per hop) in the DSP's LARGE RAM
with nine slots: the echo paths run at 22,050 Hz, so the line needs half the memory.

To verify the actual release file through the website flasher simulation:

```sh
FROST_TEST_FIRMWARE="$FROST_WORK/gp5-release/build/GP5_Frost_line_test.bin" \
  PYTHONDONTWRITEBYTECODE=1 python -m unittest discover -s tests -p test_web_flasher.py -v
```

This checks file identity, corrupt-file rejection and transfer of every section
into a simulated pedal. It does not access or flash a physical device.

Check `firmware/version.h` for the canonical base version. The build helper
derives the channel suffix and uppercase display spelling. Custom builds have
their own checksum, even if they retain
the same version text. A checksum identifies bytes; it is not a signature.

### USB audio and BLE MIDI integration

The **OpenGP5Media** source pin supplies OpenGP5 1.2.0's USB audio, resampler
and BLE MIDI drivers. Section 3 fetches both pins and section 6 includes
`--media-platform` in the release build. Omitting that option creates a
diagnostic MIDI-only build; it is not a release package.

The two processors share **one** SPI transport: 167 Frost IR/control words
plus 64 packed stereo USB frames (231 words total). The controller runs the
upstream USB resampler after its IR work. The DSP records after the stereo
effects/EQ, before playback mixing and the listening master. Separate recording
and playback staging buffers preserve the early IR exchange timing; USB
recording gains one block (64 samples) of buffering. Bypassed IRs (including
custom IR uploads), silent route-commit blocks and empty chains start their zero-stream exchange
before chain processing, leaving the controller its usual processing window.
When a route change needs different overlay modules, the first silent commit
block commits the route and the following silent blocks copy the modules from
dsp-data flash, at most 2 KB each (a full 10 KB pool adds five blocks, about
7 ms of silence), instead of one late block.
Coefficient mirroring pauses while the receive/validation/expansion stages use
the coefficient area as scratch, then resumes with the validated cabinet.
Quick recall negotiates a pre-fade handshake with the DSP. The controller
waits for two fully silent blocks before sending the full preset; commit
and two-block warm-up run under a final stereo envelope after bypass/EQ.
Older peers retain their existing recall path. This is a transition strategy,
not physical audio-continuity qualification.
DSP media code
uses the existing extended code region; firmware memory limits are unchanged.
Both IR streams remain available. Bluetooth starts before USB attachment and
uses the existing MIDI handler with separate USB/BLE SysEx parser storage.

Short device checks have exercised USB recording/playback with a BLE MIDI
connection and IR processing, and received MIDI messages over BLE. USB audio/BLE
remains experimental: long-session audio continuity and heavy-chain headroom
are not qualified. Host tests do not measure physical real-time load. It supports BLE MIDI, not
Bluetooth audio streaming. The release command in section 6 enables both features.

Native integration tests use `FROST_MEDIA_PLATFORM=/path/to/OpenGP5Media` in
the environment; without the checkout those integration tests skip.
Upstream's `platform/nds32/test/usb_audio_test.sh` checks resampling and clock
drift with modeled IO. A physical read-only status check after an authorized
flash is:

```sh
python tools/probe_media.py --stage "$FROST_WORK/gp5-media"
```

That command reports USB streaming flags, playback/recording buffer counters,
clock correction, BLE state, and MIDI queue counters. Optional `--direct off`
or `--direct on` changes volatile monitoring. Frost uses **7E 21** for this
operation: upstream's **7E 19** is already Frost's live-slot query. The USB
name stays **GP-5 Open FW** for existing Frost tools, with a new audio-profile
serial so Windows re-reads the composite descriptors; BLE advertises **Frost**.
When upgrading from an older MIDI-only build, install the complete image
(DSP, DSP-data and controller app); their shared SPI frame length differs.
No source build flashes anything by itself.

## 8. Install only when intended

Building does not install anything. Follow the [Installation Guide](Installation%20Guide.MD)
to use the browser installer. For an explicitly authorized development flash,
the staged command-line tool also supports:

```sh
python -m pip install mido python-rtmidi
python "$FROST_WORK/gp5-release/tools/gp5tool.py" flash \
  "$FROST_WORK/gp5-release/build/GP5_Frost_line_test.bin" \
  --sections dsp,dsp-data,app
```

On Windows, normally run USB-MIDI tools in native Windows Python with Windows
paths to the same stage; WSL does not automatically expose the USB-MIDI device.
This flash command is a device write. Check the exact file, backups and recovery
procedure first, and do not use it merely to validate a source change.

## 9. Website and developer structure

For a complete C effect example and registration steps, see
[Build an effect](Build%20effect.MD).

To serve the static website locally, run from the repository root:

```sh
python -m http.server 8080 --directory web
```

Open `http://localhost:8080` in Chrome/Edge. Remote hosting needs HTTPS for
browser device access. The Pages workflow is manually triggered; it publishes
a staged copy of `web/` plus the verified release firmware selected by tag.
It does not publish captures, compiler files or research output.

| Code | Responsibility |
|---|---|
| engine/chain.c, effect.c, preset.c | Processing order, instance registry, transitions and preset state |
| effects/<name>/ | DSP kernels and effect-specific state |
| firmware/controller/ | PARA/footswitch, drawing, persistent storage and DSP clients |
| firmware/dsp/ | Audio conversion, bounded servicing, transport, timing and fault guards |
| firmware/protocol/ | Shared command IDs, wire formats and request validation |
| web/ | Live editor, model/IR tools, setlist management and updater |
| tests/ | Native C fixtures and Python/JavaScript regression checks |

Keep protocol IDs stable. Derive resource constraints from the linked build,
then measure real input and transitions on hardware. Do not allocate memory,
block on IO or write flash in an audio callback. The shipping capture backend is in `effects/fcm/`; native NAM research is
not part of this product source tree.

For release packaging, `tools/package_beta.py --help` describes local ZIP
creation. The default branding mode expects an accepted baseline and verifies
unchanged DSP sections. Use `--candidate --notes /external/RELEASE_NOTES.md`
for a build with changed DSP code that still needs qualification; its manifest
records the actual changed sections and marks hardware qualification pending.
Use a baseline with USB audio/BLE enabled. Packaging rejects MIDI-only builds. The package
includes all seven guides, their linked public images, notices and checksums.

For example, after building a fresh external stage:

```sh
python tools/package_beta.py "$FROST_WORK/gp5-release" \
  --baseline "$FROST_WORK/previous-release.bin" \
  --out "$FROST_WORK/release" --candidate \
  --notes "$FROST_WORK/RELEASE_NOTES.md"
```

Firmware stays separate from website hosting. Packaging does not publish,
deploy, flash, establish audible continuity or approve a stable release.

## 10. Publish a preview release and deploy GitHub Pages

The release has one firmware file, `Frost_GP5_<version>.bin`, containing
USB audio, USB MIDI, BLE MIDI and all effect/preset/IR changes. The matching
ZIP contains this same image plus the seven guides and public images.
This is a preview release. USB audio/BLE and audible preset-switching
qualification remain open;
include the supplied release notes and mark the GitHub release as a prerelease.

1. Commit the release preparation on `main`, review it, and push `main` to
   `origin`. Wait for **Actions → Host checks** to pass. Keep binaries in ignored `build/frost-<version>/` bundles; keep
   captures and compiler output outside the source repository.
2. Open the repository's **Releases → Draft a new release**. Use the
   **tag from `manifest.json`**, targeting the release commit on `main`. Use
   `Frost <version>` as the title and paste the reviewed `RELEASE_NOTES.md`.
   For beta builds, select **Set as a pre-release**. Attach the `.bin`, matching `.zip`,
   `SHA256SUMS.txt` and `manifest.json` from the single release folder.
   Publish after reviewing the notes and remaining physical checks.
3. In **Settings → Pages → Build and deployment**, set **Source** to
   **GitHub Actions**. For a public site, check the repository visibility and
   Pages availability for your account. Do not choose `/docs`: that folder
   contains Markdown guides, not the browser application.
4. Open **Actions → Web tools (GitHub Pages) → Run workflow**. Choose branch
   **main**, enter the same release tag in **release_tag**, and run it. The tag
   must match the selected firmware's embedded version. Approve the `github-pages`
   environment if your repository requires it.
5. The workflow runs source/converter/pedal-file checks, downloads only the
   named `.bin` and `SHA256SUMS.txt` from that release, verifies the firmware
   identity/version/sections, CRC and SHA-256, and tests simulated transfer.
   It stages a copy of `web/` with that verified image and a matching download
   manifest. No firmware is committed into Git.
6. Wait for the deployment job and open its **github-pages** environment URL.
   For this repository the expected default URL is
   [Frost Studio](https://freelender.github.io/frost-gp5/). Test the demo,
   confirm **Firmware → Install Frost** shows the intended version, then
   test USB connection and the intended explicitly authorized installation.
   A successful Pages deployment does not qualify physical audio behavior.

A fork release tagged `frost-screen-YYYYMMDD` (or `frost-screen-YYYYMMDD-N`)
works too: the workflow takes its single `Frost_GP5_*.bin`, checks it against
the release's `SHA256SUMS.txt` and stages it under the version the image
carries (`tools/fork_release_image.mjs`).

**Actions → Release gate** runs the host checks on the tag of every published
release. If they fail, it turns the release back into a draft, so neither the
site nor users pick up a build with broken tests; fix, tag again and publish.

**Actions → Firmware build and size** builds the release image with the
pinned compilers on every `frost-screen-*` or `v*` tag (or by hand with
**Run workflow**), uploads it as an artifact and reports used and free DSP
resident flash, DSP variables and GP5_LARGE (`tools/flash_report.py`). It
fails when resident flash has under 256 bytes free. The same report works on
a local log: `python tools/build.py release 2>&1 | tee build.log`, then
`python tools/flash_report.py build.log`.

A blank **release_tag** deploys the editor without bundled firmware; users
can still select a local `.bin`. A missing release asset, bad checksum or
version mismatch fails the workflow before upload/deployment. Do not weaken
the checks to force a deployment: correct the release/tag/assets and rerun.
Later website-only updates can deploy against the same matching release tag.

If **Run workflow** is missing, push the workflow file to the default branch
and check that Actions are enabled. A `github-pages` approval can hold the job
until an authorized reviewer approves it. For a 404, wait for the successful
deployment and use its environment link; the project path `/frost-gp5/` is part
of the URL. Cloudflare deployment is independent of GitHub Pages.

GitHub documents [release creation](https://docs.github.com/en/repositories/releasing-projects-on-github/managing-releases-in-a-repository)
and [Pages with a custom workflow](https://docs.github.com/en/pages/getting-started-with-github-pages/using-custom-workflows-with-github-pages).
These steps guide an intended publication; local packaging never publishes
or deploys automatically.

## 11. Leave a clean checkout

Keep logs, screenshots, compiler files, private assets and one-off scripts in
`FROST_WORK`. Do not add development diaries or reports to docs/.

```sh
python tools/check_repository.py
```

Keep finished bundles in ignored `build/frost-<version>/` folders. Archive
transient host-test output with `tools/clean_build.py`; it preserves these bundles
by default (`--include-releases` explicitly archives them too). Source pushes,
host tests and emulator runs do not constitute a physical firmware qualification
or authorize deployment.
