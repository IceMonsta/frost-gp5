# NAM

Plays NAM A2 Lite captures at 48 kHz, unchanged. The model runs on the controller; this block scales the
input and the result and hands the block over the link between the two processors. An IR block after it
(`../cabinet_ir`) is played in the same trip: the controller sends back the model's sound through the cab,
or the plain input through the cab while the NAM is off.

| Source | Purpose |
|---|---|
| nam.* | The DSP's block: GAIN, LEVEL, BASS, MIDDLE, TREBLE and CAB VOL, LOW CUT and HIGH CUT for the cab a NAM of an earlier full preset still has (ignored without it) |
| ../../firmware/dsp/nam_link.h | The DSP's half of the link |
| ../../firmware/controller/nam_audio.h | The controller's half: loading, the model and the cab |
| ../../firmware/controller/nam_kernel.h | The controller's faster model kernel |

Captures and cabs are stored by the website. No private capture belongs in this directory. For user
workflows see [Website Guide](../../docs/Website%20Guide.md). For building see
[Build Firmware](../../docs/Build%20Firmware.md).
