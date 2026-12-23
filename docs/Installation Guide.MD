<p align="center"><img src="../assets/branding/frost_logo.webp" alt="GP-5 Frost" width="340"></p>

# Installation Guide

Install Frost on a **Valeton GP-5** through USB. You do not need to build the
source if you have a supplied firmware file.

## 1. Prepare

You need a powered GP-5, a USB **data** cable, desktop Chrome, Edge or Opera, and
the matching Frost `.bin` extracted from your release/tester ZIP.
Open [Frost Studio](https://freelender.github.io/frost-gp5/).

Frost replaces the pedal's application firmware. Keep your sounds backed up
and read the recovery steps below before installing.

The release is one firmware image: `Frost_GP5_<version>.bin`. It includes
all effect/preset/IR changes, USB audio, USB MIDI and BLE MIDI. USB audio/BLE
still needs long-session and DAW qualification. Bluetooth provides wireless
MIDI control; streaming music from a phone is not implemented.
See [Build Firmware](Build%20Firmware.md) for source builds.

## 2. Back up your sounds

1. For stock Valeton firmware, use Valeton's editor to back up stock presets.
   Frost leaves them in the pedal but cannot show or play them.
2. For an existing Frost installation, connect in Frost Studio, open
   **Presets → Back up everything**, and keep the `.frostbackup` file.
3. Keep stock and Frost backups separately; they are different formats.
   From Frost 0.1 or 0.2, install 0.3.0 and let it start once before installing
   0.4.0 or later: only 0.3.0 converts those presets.

Firmware updates preserve existing Frost storage. Backups do not include
unsaved live edits, so save those to a preset first.

## 3. Connect

1. Turn listening volume down and power the GP-5 normally.
2. Connect the pedal directly to the computer with the data cable.
3. Close other pedal editors and browser tabs using the GP-5.
4. Open Frost Studio and allow MIDI/SysEx access when asked.

If no MIDI device appears, check browser permission and try another cable or
USB port. Charge-only cables cannot transfer firmware.

## 4. Choose the firmware

1. Open **Firmware** in the website sidebar.
2. Click **Drop a firmware .bin**, or drag the extracted `.bin` into the box.
3. Read the detected version and section list before proceeding.

Each release comes with its `.bin`, release notes and a `SHA256SUMS.txt` file
with the firmware's checksum. After installing, check that GLOBAL SETTINGS →
SYSTEM → VERSION shows the version of the release you installed.

A custom source build has its own checksum. Use its build manifest and do
not assume it matches the supplied image. A ZIP, `.nam`, WAV or backup is
not a firmware file.

Some website releases offer a bundled **Install Frost** button. If it is
unavailable, choose the supplied local `.bin`; separate-file firmware delivery
does not require a firmware download on the site.

## 5. Install

1. Click the install button for your selected image.
2. Read and approve the confirmation for the intended GP-5.
3. Leave power and USB connected. Update mode is entered automatically when
   possible. Allow around 90 seconds for the complete image.
4. Wait for completion and the pedal's restart.
5. Reconnect in the website; reload the page if needed.

The Frost image contains DSP, DSP-data and controller app sections. It does
not replace the Frost user-preset/model-storage area. Do not unplug during
transfer. If only reconnection fails, inspect the pedal first rather than
immediately repeating a completed flash.

## 6. Check the result

1. Hold **PARA** on a home screen to open GLOBAL SETTINGS.
2. Open **SYSTEM** and find **VERSION**. It shows the installed version.
3. Choose **BACK** to leave the menu, then **BACK** again to leave Settings.

<p align="center"><img src="../assets/docs/screen-settings-system.png" alt="GLOBAL SETTINGS → SYSTEM shows the installed firmware version" width="330"><br><sub>GLOBAL SETTINGS → SYSTEM shows the installed firmware version</sub></p>

4. At low volume, select a preset and play through the normal audio output.
   Also test USB recording/playback and your DIRECT MONITORING setting
   before relying on the computer audio path.
5. Play while switching between two presets sharing an IR, then between
   two using different IRs. Check for crackles, unexpected silence and slow
   controls, first without computer monitoring, then with your intended DAW.
6. Change Chain → Preset and Preset → Chain.
   Confirm audio resumes after saving the home-screen setting.

First use with empty Frost storage supplies 20 editable factory presets. They
use Frost's own amp heads, so they play before you load a NAM capture.
An existing Frost bank is retained. A firmware update does not need a factory
reset; that reset erases user data.

## Recovery

1. Disconnect pedal power.
2. Hold the **footswitch and PARA knob** while reconnecting power to enter
   the factory update mode.
3. Keep USB connected, open the website's Firmware page and choose the
   intended firmware file.
4. Install again and wait for completion. Check power, cable and other MIDI
   applications if communication fails.

To return to stock, obtain the correct official GP-5 image from Valeton and
choose it in the same installer. Stock firmware is not distributed here.
**Valeton's firmware erases all NAM files stored in the pedal**, because it is larger
than Frost and needs that space. Your Frost presets, IRs and settings stay and are
there again when you reinstall Frost. Open **Presets → Back up everything** first and
restore that file afterwards to get the NAM files back.
Use your stock backup with the stock editor; a Frost backup is not converted
into Valeton presets by changing firmware.

## Troubleshooting

| Problem | Check |
|---|---|
| No pedal listed | Desktop Chrome/Edge, data cable, MIDI permission and competing editors closed |
| "No GP-5 found on USB" on Windows, and Device Manager shows the pedal under *Universal Serial Bus devices* | A WinUSB driver (often from Zadig, provider libwdi) has taken the pedal: see [No MIDI port on Windows](#no-midi-port-on-windows) |
| File rejected | Extract the ZIP and select its GP-5 `.bin`; copy/download again if corrupted |
| Old website information | Hard reload with Ctrl+Shift+R and select the file again |
| Interrupted update | Use the factory update-mode procedure above |
| "Reached the pedal damaged" (error code 01), nothing written | Unplug and reconnect: the pedal keeps its current firmware. This is not the DSP updater fault: see [Error code 01](#error-code-01) |
| "Did not answer the erase" (no answer), nothing written | Unplug and reconnect, then retry with another data cable, no hub and other MIDI applications closed. If it happens every time, see [DSP updater fault](#dsp-updater-fault) |
| Transfer finished, reconnect failed | Check the pedal, reconnect USB and reload before considering another update |

## No MIDI port on Windows

The website talks to the pedal over USB MIDI. If a WinUSB driver is installed
for the whole pedal (Device Manager lists **GP-5 Open FW** under **Universal
Serial Bus devices**, often with the driver provider **libwdi**, as Zadig
installs it), Windows does not create the pedal's audio and MIDI devices, so
the website reports "No GP-5 found on USB". `chrome://usb-internals` may still
list the pedal: that view shows the raw USB device, not its MIDI port. Frost
does not install this driver; another tool did. Remove it:

1. Connect the pedal and open **Device Manager**.
2. Under **Universal Serial Bus devices**, right-click **GP-5 Open FW** and
   choose **Uninstall device**.
3. Tick **Attempt to remove the driver for this device** and confirm.
4. Unplug the pedal and connect it again. It should now appear under
   **Sound, video and game controllers**; reload the website.

If the checkbox is missing or the WinUSB driver comes back, remove its
package from a terminal opened as administrator: run
`pnputil /enum-drivers`, find the `oemNN.inf` entry whose provider is
libwdi, run `pnputil /delete-driver oemNN.inf /uninstall` with that name,
then connect the pedal again.

## Error code 01

The install may stop at the erase of the first DSP section (`dsp`) with
**error code 01**, before anything is written. Error 01 means the pedal
received a **damaged** message. It is not the DSP updater fault below: a
pedal with that fault does not answer at all.

The likely cause is Windows 11. Since updates in early 2026 (KB5074105,
KB5077181), Windows may split a long MIDI message over several USB packets.
The pedal's update mode reads each packet as a whole message, so it refuses
the pieces. Valeton Suite can fail the same way. Microsoft tracks this in
[microsoft/MIDI #944](https://github.com/microsoft/MIDI/issues/944), where
owners of other Valeton pedals fixed it by changing the driver:

1. Connect the pedal and open **Device Manager**.
2. Under **Sound, video and game controllers**, right-click the GP-5's MIDI
   entry and choose **Update driver**.
3. Choose **Browse my computer for drivers**, then **Let me pick from a list
   of available drivers on my computer**.
4. Choose **USB Audio Device** instead of **UsbMidi2-ACX**. If it is not
   listed, clear **Show compatible hardware**.
5. Put the pedal in update mode (hold the footswitch and PARA while you
   connect it) and check its entry again: Windows may list the pedal
   separately in update mode.
6. Install again.

Windows may switch back to the other driver after an update. Installing from
a Mac, Linux or Windows 10 avoids the problem. On any system, connect the
pedal directly (no hub) and try another cable, port or computer if it
persists. These steps come from the OpenGP5 project's
[known limits](https://opengp5.github.io/docs/platform/known-limits/#windows-11-error-code-01)
and have not yet been confirmed on a GP-5; please report how they went.

## DSP updater fault

Some GP-5s have a fault in the updater of their audio processor (the DSP).
It blocks **every** firmware update, Valeton's included. It is a fault of
the pedal, not of Frost, and it was found and fixed by the OpenGP5 project.

**Symptoms** (all of them):

- The install stops at the erase of the first DSP section (`dsp`), before
  anything is written: "did not answer the erase" (no answer). Error code
  01 is a different problem: see [Error code 01](#error-code-01).
- It happens every time, with every tool and every computer. Valeton Suite
  stays at 0 %.
- Unplugging and reconnecting the pedal starts its current firmware again.

**Fix:** follow OpenGP5's [J7 recovery](https://opengp5.github.io/docs/platform/j7-recovery/).
In short:

1. Open the pedal and connect an **FT232H** USB board to the **J7** header
   next to the DSP chip (three wires).
2. Get the stalled updater moving for one session with OpenGP5's tools.
3. Install an OpenGP5 build that supports `tickfix` (for example its tremolo).
4. Apply the permanent four-byte fix with `gp5tool.py tickfix --apply`.
5. Install Frost through the website as usual. Later updates, Frost's and
   Valeton's, then work without the adapter.

Opening the pedal and wiring J7 is at your own risk: a wiring mistake can
damage it. Frost cannot apply the fix itself. If you are not comfortable
with this, keep Valeton's firmware. Please report the result, and the
pedal's purchase date, so we can track which units are affected.

Next: [User Guide](User%20Guide.md) · [Effects list](Effects%20list.md) · [Website Guide](Website%20Guide.md).
