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
SYSTEM > VERSION then shows `0.4.0-F1216`; `FROST_VERSION`, the filenames and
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
archives; it needs internet access. Later builds reuse
these dependencies. Defaults live in `../local-build/`; `--work` or `FROST_WORK`
can select another external directory. `--platform`, `--media-platform`,
`--toolchains` and `--cab` can reuse existing dependencies. The built-in cabinet
is not downloaded: put it at `<work>/assets/cookie-monster-512-48k.cab` or name it
with `--cab`.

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

### Other native NAM images

Two earlier images are kept for comparison: section 6 builds Frost itself.

#### Native NAM reference build

The experimental 48 kHz baseline builds the pinned OpenGP5 NAM-Loader for
the GP-5. It uses NAM-Loader's own controls and capture/cabinet storage. Use
it to compare native A2-Lite and controller cabinet processing while developing
the Frost profile.

From the Frost repository in Linux or WSL, with the toolchains from section 4:

```sh
python3 -B tools/build_native_nam_baseline.py \
  --work "$FROST_WORK/native-nam-reference" --toolchains "$FROST_WORK/toolchains"
```

Use a fresh work directory. The tool checks the GP-5 container and retains the
image, both ELFs, section listings and build identity in that directory. This
command does not access a pedal.

#### Experimental Frost native NAM image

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
The profile is separate from Frost. Device timing and sound require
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

## 6. Build Frost

Frost runs at 48 kHz, with nine slots and a native A2-Lite NAM block. (Released
versions, called regular Frost here, run at 44.1 kHz and play converted models;
their source is the main branch and its tags.) A chain takes one NAM and one
IR block, and the IR block stays right after the NAM. They play the
captures and cabinets stored from the website. One cab is built in, but no
capture: a NAM without one passes the guitar through. The effects were
tuned at 44.1 kHz and retuned for this rate; `tests/test_native_rate.py` checks them
against their stored levels. The whole model and the cab run on the controller,
in one trip over the link, so the pair adds no more delay than one of them. Next to a NAM
and an IR block there is room for seven effects.
The pedal refuses chains over the DSP limit. The costs it adds up
(`engine/load_costs.h`) were measured on the pedal, each
effect alone. New blocks start off.

Presets, settings and cabinets (CAB 1 to 42) share regular Frost's files and places.
The captures have their own, `0x060000-0x13BFFF`: 55 slots of two copies each, so an
interrupted write keeps the old file. The flash driver refuses every other address.
The first 30 slots are where the image above keeps its captures. Its cabs are not used. A preset saved here is record version 4: version 3
with the NAM's capture as MODEL and the IR block's cab in the second IR reference
(in the first without a NAM). Regular
Frost shows such a place as empty. A regular Frost preset loads with its NAM block
off and without a capture; its stored record changes only when you save over it.
A preset of an earlier 48 kHz build, whose NAM had a cab of its own, loads with an IR block
playing the built-in one. With all nine blocks in use the cab stays in its NAM block. At power-on only a
version 4 preset is loaded. Saving is refused while the pedal still holds `pst-*`
or `psn-*` presets, which regular Frost has to convert first.

A write runs in short pieces between audio blocks, so a save takes some seconds
while you play on. The old copy counts until the new one has been read back.
Recording stays mono. The website editor works with this build and also loads the
NAM block's captures and cabs over USB: see
[Website Guide](Website%20Guide.md#48-khz-frost). Its effect list,
`web/effects-48k.json`, comes from `tools/export_effects.py`, with the
effect code sizes of the last image in `tools/overlay_bytes_48k.json`.

Effects that fill the delay memory hold less time at this rate: DELAY 459 ms (500),
DUALECHO 915 (1000), REVERSE 650 (700), ANTDLY 150 (165), HAVOC 85 (90) and GRAIN
918 (1000). The largest SHIMMER and VERBITY2 rooms are about 8 % smaller. A longer
time in an old preset plays at the maximum. A tapped beat that does not fit plays as its half.

```sh
python3 -B tools/build_native_frost.py \
  --work "$FROST_WORK/frost-merged-48k" --toolchains "$FROST_WORK/toolchains" \
  --platform "$FROST_WORK/OpenGP5" --media-platform "$FROST_WORK/OpenGP5Media" \
  --cab "$FROST_WORK/cab-512-48k.cab"
```

It needs Clang and the same cab file as the image above. No capture is needed: the tests use one
with random weights that the tool makes up, which does not go into the image. Release images use the
"Cookie Monster" cab (CC0, see `THIRD_PARTY_NOTICES.md`). The
tool runs both processors' link code and the screens on the computer, then writes
`GP-5_Frost_Merged_48k.bin` to the work directory. It never accesses a pedal.
`tools/build.py` (see "Quick build") runs this tool and packages its image.

## 7. Check and identify the output

```sh
python "$FROST_WORK/frost-merged-48k/stage/tools/gp5tool.py" check \
  "$FROST_WORK/frost-merged-48k/GP-5_Frost_Merged_48k.bin"
sha256sum "$FROST_WORK/frost-merged-48k/GP-5_Frost_Merged_48k.bin"
```

The build script also checks the package and prints DSP/controller sizes.
Review failures instead of ignoring memory overflows. Keep the stage's
`frost-input.json` and `build/audit/dsp.elf` alongside the image outside source.
The playable image contains DSP, DSP-data and controller app sections; it
does not replace user asset/preset storage.

The chain length is `FROST_SLOT_COUNT` in `engine/metadata.h` (9), and
`FROST_PARAMETERS` is 10. `tools/slot_layout.py` mirrors the wire and storage layouts.

Current storage version **6** uses `psx-0..psx-6`, nine 436-byte preset records
per file (60 presets total). Record version 4 keeps the name and order header,
a CTL u16 at 30, nine 44-byte slots (type, enabled, bypass, count, ten float32
values), two IR references at 428, and a CRC32 at 432. There are still 42
custom cabinet slots. Cabinet and global settings formats are unchanged. In
version 4 the NAM block's MODEL names a stored capture; with a NAM in the chain the second
reference is the IR block's. Version 5, in 48 kHz test builds, also kept 20 cabs next to 30 captures.

Version 3 records of regular Frost load as they are, with the NAM block off. The
firmware does not convert six-slot `pst-*` or eight-parameter `psn-*` presets: it
leaves them alone and refuses to save until regular Frost 0.2 has converted them.
Regular Frost shows version 4 records as empty places.
The website and Python tools read record versions 1 to 4 and convert for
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
with nine slots: the echo paths run at 24,000 Hz, so the line needs half the memory.

To verify the actual release file through the website flasher simulation:

```sh
FROST_TEST_FIRMWARE="$FROST_WORK/frost-merged-48k/GP-5_Frost_Merged_48k.bin" \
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
and BLE MIDI drivers. Section 3 fetches both pins and section 6 passes
them as `--platform` and `--media-platform`.

The two processors share **one** SPI transport of 264 words per 64-sample block
(`firmware/protocol/ir_link_wire.h`). It carries the block to the model and
cabinet on the controller and back, and the USB audio both ways. The DSP records
after the stereo effects/EQ, before playback mixing and the listening master.
When a route change needs different overlay modules, the first silent commit
block commits the route and the following silent blocks copy the modules from
dsp-data flash, at most 2 KB each (a full 10 KB pool adds five blocks, about
7 ms of silence), instead of one late block.
Quick recall negotiates a pre-fade handshake with the DSP. The controller
waits for two fully silent blocks before sending the full preset; commit
and two-block warm-up run under a final stereo envelope after bypass/EQ.
Older peers retain their existing recall path. This is a transition strategy,
not physical audio-continuity qualification.
DSP media code
uses the existing extended code region; firmware memory limits are unchanged.
Bluetooth starts before USB attachment and
uses the existing MIDI handler with separate USB/BLE SysEx parser storage.

Short device checks have exercised USB recording/playback with a BLE MIDI
connection and IR processing, and received MIDI messages over BLE. USB audio/BLE
remains experimental: long-session audio continuity and heavy-chain headroom
are not qualified. Host tests do not measure physical real-time load. It supports BLE MIDI, not
Bluetooth audio streaming. The build in section 6 has both features.

Native integration tests use `FROST_MEDIA_PLATFORM=/path/to/OpenGP5Media` in
the environment; without the checkout those integration tests skip.
Upstream's `platform/nds32/test/usb_audio_test.sh` checks resampling and clock
drift with modeled IO. A physical read-only status check after an authorized
flash is:

```sh
python tools/probe_media.py --stage "$FROST_WORK/frost-merged-48k/stage"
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
python "$FROST_WORK/frost-merged-48k/stage/tools/gp5tool.py" flash \
  "$FROST_WORK/frost-merged-48k/GP-5_Frost_Merged_48k.bin" \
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
block on IO or write flash in an audio callback. The NAM itself runs in
`firmware/controller/nam_audio.h`; `effects/nam/` is its block on the DSP.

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
