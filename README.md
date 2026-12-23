<p align="center"><img src="assets/branding/frost_logo.webp" alt="GP-5 Frost" width="560"></p>

<h1 align="center">Frost</h1>

<p align="center"><b>Custom guitar effects firmware for the Valeton GP-5.</b></p>

<p align="center">

[Installation](docs/Installation%20Guide.MD) · [Pedal guide](docs/User%20Guide.md) · [Effects list](docs/Effects%20list.md) · [Website guide](docs/Website%20Guide.md) · [MIDI commands](docs/MIDI%20Command.md) · [Build firmware](docs/Build%20Firmware.md)

</p>

## What is Frost?

Frost is alternative firmware for the Valeton GP-5, with an editable signal
chain, amp models, cabinet impulse responses and presets. Shape your sound
with the pedal's controls or use the companion website to edit effects,
manage models and cabinets, and organize songs for performance.

<table><tr>
<td align="center"><img src="assets/docs/screen-chain-medium.png" alt="Chain view" width="260"><br><sub>Chain view, input to output</sub></td>
<td align="center"><img src="assets/docs/screen-stomp.png" alt="Stomp view" width="260"><br><sub>Stomp: one block, large</sub></td>
<td align="center"><img src="assets/docs/screen-list-song.png" alt="Setlist song card" width="260"><br><sub>Setlist: songs and parts</sub></td>
</tr></table>

Frost is preview firmware for the Valeton GP-5. The installed version is shown
in GLOBAL SETTINGS → SYSTEM → VERSION; release notes come with each release.

## Features

- **Nine-slot signal chain:** select effects, adjust parameters, change their
  order and bypass individual blocks.
- **85 effect and amp types:** drives, distortion, dynamics, EQ, modulation,
  delay, reverb, pitch effects, acoustic simulation and eight amp-head voices.
- **NAM captures:** play NAM A2 captures (the A2 Lite part of the file) natively,
  with 55 positions for your captures. The firmware contains no capture: add your own.
- **Cabinet IRs:** a built-in cabinet plus 42 custom cabinet positions.
- **60 editable presets:** 20 factory sounds on first use and space for your
  own sounds. Existing Frost presets survive firmware updates.
- **Pedal screens:** the Chain or Stomp home screen, plus a LIST screen
  before block 1 with the current preset or the current song part.
- **Songs and setlists:** assign presets to song parts and advance them with
  the footswitch.
- **Tuner and global settings:** tuning reference, input/output levels,
  cabinet override, three-band global output EQ and display preferences.
- **USB MIDI:** preset recall, every effect’s parameters and switches, expression,
  tap tempo, tuner, scene masks, global bypass and incoming MIDI Clock.
  See the [MIDI guide](docs/MIDI%20Command.md) for mappings and USB host requirements.
- **USB audio:** stereo 16-bit 48 kHz recording/playback and a saved Direct
  Monitoring switch. DAW/backend compatibility remains under test.
- **Bluetooth MIDI:** receive BLE MIDI with a saved Bluetooth on/off switch.
  Phone/computer music streaming is not implemented.
- **Browser tools:** live editing with named model/cabinet selectors, a shared
  **NAMs & IRs** library with import, rename and download, preset management
  and patch loading, backups and USB firmware installation.

This source runs at 48 kHz and plays NAM A2 Lite natively. The released Frost
versions run at 44.1 kHz and play converted approximations (FCM) instead; the
website serves both. The 48 kHz firmware has no release package yet: see
[Build Firmware](docs/Build%20Firmware.md#6-build-frost).
Heavy chains can exceed the DSP budget. Preset changes do not provide
effect-tail spillover. Recall fades through a silent gap; changed custom IRs
still take time to load. Storage writes can briefly interrupt audio.
The latest transition changes have passed focused device telemetry checks,
but click-free switching and professional live use remain unqualified.

The release firmware includes **USB audio and Bluetooth MIDI** alongside all
effect, preset and IR changes; see the [build guide](docs/Build%20Firmware.md).
It adds stereo 16-bit recording/playback at 48 kHz and BLE MIDI control.
Short device checks cover USB recording/playback and BLE MIDI reception.
USB audio/BLE remains experimental; long-session stability and heavy-chain load
still need qualification. Bluetooth phone-audio streaming is not implemented.

## Getting started

1. Follow the [Installation Guide](docs/Installation%20Guide.MD) to back up
   your sounds and install the matching firmware file.
2. Read the [User Guide](docs/User%20Guide.md) for controls, presets, tuning
   and performance workflows, the [Pedal Screens](docs/Pedal%20Screens.md) guide
   for every screen and menu on the pedal, and the [Effects list](docs/Effects%20list.md)
   for every effect and amp.
3. Open [Frost Studio](https://freelender.github.io/frost-gp5/) and follow the
   [Website Guide](docs/Website%20Guide.md) to connect and manage your pedal.

<p align="center"><img src="assets/docs/website-live-editor.webp" alt="Frost Studio Editor with preset arrows, named NAM model selector and Replace effect button" width="760"><br><sub>Editor: preset selection, named captures and live controls (simulated pedal with made-up names)</sub></p>

Developers: see [Build Firmware](docs/Build%20Firmware.md) and
[CONTRIBUTING.md](CONTRIBUTING.md).
To write a custom effect, follow [Build an effect](docs/Build%20effect.MD).

## License

Frost is licensed under the [MIT License](LICENSE). Adapted components retain
their notices in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
Private captures, user IR files, compiler archives and stock firmware are not
distributed as source. Valeton and GP-5 are trademarks of their respective
owners; Frost is an independent project. Frost's effect and amp models use
their own names; the products that inspired them are listed in the
[Effects list](docs/Effects%20list.md) only to describe their sound.
All such names are trademarks of their respective owners, who are not
affiliated with or endorsing Frost.

Pedal screen images are rendered from the firmware's own display code;
website images use a local documentation demo with synthetic preset, capture
and cabinet names. They do not show a connected pedal or measured audio results.

## Support the project

If Frost is useful to you, you can help support its development:

**[Support Frost on Ko-fi](https://ko-fi.com/freelender)**

## Credits

Frost builds on the work of [OpenGP5](https://github.com/OpenGP5) and its
contributors. Special thanks to [ignapams-lang](https://github.com/ignapams-lang),
[felipe2tecnologia](https://github.com/felipe2tecnologia), and
[ShimShamSam](https://github.com/ShimShamSam) for their contributions to Frost.

Thanks also to everyone testing Frost and reporting reproducible issues.
