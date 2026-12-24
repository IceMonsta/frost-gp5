<p align="center"><img src="../assets/branding/frost_logo.webp" alt="GP-5 Frost" width="340"></p>

# MIDI commands — setup and examples

Set your controller to **MIDI channel 1**.

The release firmware also accepts these same
messages from a BLE MIDI client. It advertises as **Frost**. BLE MIDI is
wireless control, not Bluetooth audio; firmware installation remains USB-only.
See [Build Firmware](Build%20Firmware.md) for the profile and qualification status.
You can use these instructions in a controller editor without typing raw MIDI bytes.

Start here: [Load a preset](#load-a-preset) ·
[Switch effects on/off](#switch-an-effect-on-or-off) ·
[Set a block parameter](#set-a-block-parameter) ·
[Choose the MIDI value](#choose-the-midi-value) ·
[All effect controls](#effect-control-lookup) ·
[Connect your controller](#connect-a-controller).

## Load a preset

Choose **PC / Program Change**, channel **1**. PC selects a saved preset or
navigates between presets. CC changes controls and performance settings.

| Saved preset / action | Program number sent over MIDI |
|---|---|
| 01 | **0** |
| 02 | **1** |
| 03 | **2** |
| 10 | **9** |
| 20 | **19** |
| 60 | **59** |
| Previous preset | **100** |
| Next preset | **101** |

Some controller editors show program numbers as 1–128 while others show 0–127.
The table gives the actual number sent over MIDI. If your editor starts at 1,
its displayed program 1 normally sends MIDI program 0. Empty preset positions
and programs 60–99 and 102–127 are ignored.

While a custom IR is loading, a new Program Change queues the latest selected
preset and cancels obsolete upload work at a safe boundary. Changed IRs still
take time to load, and preset changes include a silent gap with no tail spillover.

For navigation buttons, use **PC 100** for the previous preset position,
or **PC 101** for the next one, on channel 1. Navigation stops at empty positions too
(an empty position is an empty chain) and wraps at the end. Send one Program Change per press; no release message is needed.

For a relative encoder, send **CC 113** on channel 1 with **1** for Next
or **127** for Previous (one step in 7-bit two's complement). All other values,
including a button release of 0, are ignored. A second message in the same
direction within 40 ms counts as the same detent, for encoders that send two
messages per click.

## Switch an effect on or off

Use **CC**, channel **1**. CC 0 bypasses the whole chain; CC 1–9 switch
individual blocks without changing LEVEL, MIX or any other control.

| Block / action | CC number | MIDI value to turn OFF | MIDI value to turn ON |
|---|---|---|---|
| Global bypass | **0** | **0** (processed) | **127** (dry) |
| 1 | **1** | **0** | **127** |
| 2 | **2** | **0** | **127** |
| 3 | **3** | **0** | **127** |
| 4 | **4** | **0** | **127** |
| 5 | **5** | **0** | **127** |
| 6 | **6** | **0** | **127** |
| 7 | **7** | **0** | **127** |
| 8 | **8** | **0** | **127** |
| 9 | **9** | **0** | **127** |

Example: DELAY in block 1 → **CC 1, value 127** turns it on.
**CC 1, value 0** turns it off.

For one button that alternates on/off, select your controller's **toggle**
mode and configure alternating values **127 and 0**. Sending 127 repeatedly
keeps the effect on; Frost does not invert the state with each message.
Values 0–63 mean off and 64–127 mean on, but using 0/127 is simplest.
Empty blocks cannot be enabled.

**Global bypass (CC 0)** crossfades the processed output to the dry input. It keeps
each block's on/off state and IR transport running; turning it off restores
the processed sound. It remains active across preset changes until turned
off or the pedal restarts, and is not stored in presets.

Input gain, global output EQ, master output controls and safety mutes still
apply. Software bypass consumes the chain's normal DSP budget and does not
recover a DSP overload or numeric fault. See the
[User Guide troubleshooting table](User%20Guide.md#troubleshooting) for fault recovery.

## Set a block parameter

Send **CC / Control Change** on **channel 1**. Use the block number followed
by the parameter index (0–9):

- **Block 2 Param 0 = CC 20**
- **Block 2 Param 2 = CC 22**
- **Block 5 Param 9 = CC 59**

Find the parameter index in the [effect control lookup](#effect-control-lookup).
For example, DELAY MIX is **Param 2**. In block 2, send **CC 22, value 25**
to set MIX to **25**. Moving the effect to another block changes its CC numbers.
Save the preset on the pedal to keep the change.

| Parameter | Block 1 | Block 2 | Block 3 | Block 4 | Block 5 | Block 6 | Block 7 | Block 8 | Block 9 |
|---|---|---|---|---|---|---|---|---|---|
| Param 0 | 10 | 20 | 30 | 40 | 50 | 60 | 70 | 80 | 90 |
| Param 1 | 11 | 21 | 31 | 41 | 51 | 61 | 71 | 81 | 91 |
| Param 2 | 12 | 22 | 32 | 42 | 52 | 62 | 72 | 82 | 92 |
| Param 3 | 13 | 23 | 33 | 43 | 53 | 63 | 73 | 83 | 93 |
| Param 4 | 14 | 24 | 34 | 44 | 54 | 64 | 74 | 84 | 94 |
| Param 5 | 15 | 25 | 35 | 45 | 55 | 65 | 75 | 85 | 95 |
| Param 6 | 16 | 26 | 36 | 46 | 56 | 66 | 76 | 86 | 96 |
| Param 7 | 17 | 27 | 37 | 47 | 57 | 67 | 77 | 87 | 97 |
| Param 8 | 18 | 28 | 38 | 48 | 58 | 68 | 78 | 88 | 98 |
| Param 9 | 19 | 29 | 39 | 49 | 59 | 69 | 79 | 89 | 99 |

For control ranges within 0–127, send the desired value directly. Signed
and larger ranges use scaling; [Choose the MIDI value](#choose-the-midi-value)
explains how.

The IR **CAB file selector**, TYPE, POSITION, REMOVE, PRESETS and other
menu actions are not effect parameters.

## Choose the MIDI value

### Direct values for ranges within 0–127

For a parameter whose entire **control-integer range** is within 0–127, the
MIDI value is that control integer. LEVEL 50 is value **50**; MIX 25 is **25**.
Values below the minimum clamp to the minimum, and values above the maximum
clamp to the maximum. LEVEL 127 therefore sets LEVEL **100**, and BITS 0 sets
BITS **2**. Values are rounded to the control's supported steps.

Fractional controls use the pedal's scaled control integers: a RATIO stored
with scale 10 uses **15** for 1.5. Eligibility is based on those integers,
not just the displayed maximum. A RATE whose integers run from 5 to 500 uses
scaling even though the display shows 0.05–5.00 Hz.

### Named choices, such as MODE or PICKUP

Send the zero-based choice index: **0** for the first choice, **1** for the
second, **2** for the third, and so on. Values above the last choice select
that last choice.

Example: SPACE MODE choices are ROOM, HALL, PLATE, MOD.
PLATE is the third choice → **MIDI value 2**.
With SPACE in block 6, MODE is control 4 → **CC 63, value 2**.

### Signed and larger ranges

Parameters with a negative minimum or a control-integer maximum above 127
scale MIDI **0–127** across their whole range: 0 sets the minimum,
127 sets the maximum. Intermediate values round to supported steps.
This includes signed EQ gains and most time/frequency controls.

There are only 128 MIDI positions, so some exact values cannot be reached.
For an exact value that MIDI cannot select, use the website or the pedal.
For delay timing, [tap tempo](#tap-tempo-and-midi-clock) is often easier.

### Ready-to-enter examples

Every row uses **CC / Control Change, channel 1**. These examples depend on
the named effect being in the stated block. Parameter indices count from 0, left to right.

CC = block position × 10 + parameter index.

| What you want | Block position | Parameter index | CC number | MIDI value | Result on pedal |
|---|---|---|---|---|---|
| DELAY MIX 25 | 1 | 2 | **12** | **25** | MIX **25** |
| DELAY MIX 50 | 1 | 2 | **12** | **50** | MIX **50** |
| DELAY REPEAT 70 | 1 | 1 | **11** | **70** | REPEAT **70** |
| DELAY MIX 25 | 5 | 2 | **52** | **25** | MIX **25** |
| DIGI feedback 30 | 5 | 1 | **51** | **30** | F.BACK **30** |
| DIGI time about 400 ms | 5 | 2 | **52** | **62** | TIME **398 ms** (nearest selectable value) |
| IR VOL 80 | 4 | 0 | **40** | **80** | VOL **80** |
| CHORUS rate 1.00 Hz | 6 | 0 | **60** | **24** | RATE **1.00 Hz** |
| SPACE mode Plate | 6 | 3 | **63** | **2** | MODE **PLATE** |

## Other performance buttons

Choose **CC**, channel **1**:

| Button / action | CC number | MIDI value to enter |
|---|---|---|
| Overall volume | **100** | **0–127** |
| Expression | **101** | **0–127**, scaled across the target range |
| Expression block | **102** | **0–8**, zero-based chain position |
| Expression parameter | **103** | **0–9**, zero-based parameter index |
| Tap tempo | **104** | **127** once per tap |
| Tuner | **105** | **0** OFF / **127** ON |
| Scene: blocks 1–6 | **106** | [See the scene table below](#scenes) |
| Scene: blocks 7–9 | **107** | [See the scene table below](#scenes) |
| Follow incoming MIDI Clock | **108** | **0** OFF / **127** ON |
| Footswitch tap tempo | **109** | **0** OFF / **127** ON |
| Tap note 1/4 / dotted 1/8 / 1/8 | **110** | **0** / **1** / **2** |
| Footswitch tap target | **111** | **0** SELECTED / **127** GLOBAL |
| Relative preset step | **113** | **1** Next / **127** Previous |
| Utility CC range | **100–127** | Assigned actions as listed above |
| Unassigned utilities | **112**, **114–127** | Ignored |

Set tuner toggle buttons to alternate **127 / 0**.
Set tap tempo buttons to send **127 on press** and nothing, or **0**, on
release. Preset-navigation buttons send **PC 100** or **PC 101** once per press,
with no release message.

## Assign an expression pedal

For full pedal travel, select a target with **CC 102** (zero-based block index)
and **CC 103** (zero-based parameter index), then send **CC 101** from the pedal.
CC 101 always scales 0–127 across the target's full range, including controls
that use raw values through their direct CCs. The target remains until
reassigned or restarted and follows chain position across patch changes.
Until a target is assigned, expression controls input volume while no WAH
with EXP ON is switched on. See [Expression pedal as input volume](#expression-pedal-as-input-volume).

Example: sweep **DELAY MIX in block 1**: send **CC 102 = 0**, **CC 103 = 2**,
then configure the expression pedal for **CC 101**, heel **0**, toe **127**.
MIX sweeps 0–100 across the full travel. For a smaller MIX 10–80 sweep,
set the controller's MIDI limits to **13–102**.

Alternatively send the parameter's own CC. For DELAY MIX in block 1, **CC 12** accepts
0–100 directly, so configure heel **0**, toe **100**; values 101–127 remain
at MIX 100. A smaller MIX 10–80 sweep uses MIDI **10–80** on this direct CC.
For DELAY MIX in block 5, use **CC 52** with the same direct 0–100 range.
Moving a block changes its direct parameter CC.

**CC 100** sets overall volume from **0–127**: 0 mutes, and 127 gives the
full level set by the physical volume control and global output level.
Expression routing and volume are volatile and are not stored in presets.

### Expression pedal as input volume

By default, **CC 101** is an input volume pedal: heel (0) is silent and toe
(127) is full volume, with an audio-style taper (half travel is about −12 dB).
It acts at the input, ahead of the whole chain, so it cleans up drives and
amps like a guitar's volume knob, and delay and reverb tails keep ringing
when you swell down. Like the WAH, each new pedal value is reached in a
straight glide lasting about as long as the gap since the previous one (6 to
40 ms), so a 128-step pedal swells smoothly instead of stepping. Until the pedal first moves after start-up the volume is full.

While a **WAH** block with **EXP ON** is switched on, the pedal drives the
WAH instead and the input volume returns to full. Switch the WAH off and the
volume follows the pedal again from where it rests, so rock the pedal toward
the toe before switching the WAH off if you want full volume straight away.
Sending CC 102 or CC 103 (above) replaces the input volume with that target
until restart. CC 100 is a separate overall output volume.

### Expression pedal and WAH

A **WAH** block with **EXP ON** (the default) takes **CC 101** directly: heel
(value 0) is about 350 Hz, toe (127) about 2.2 kHz, whichever block the WAH
is in, while that WAH is switched on. Each new pedal value is reached in a straight glide lasting about as
long as the gap since the previous one (5 to 40 ms), so a pedal that sends
128 steps sweeps smoothly instead of stepping. A pedal flickering between two
neighbouring values at rest is ignored. While a WAH with EXP ON is switched
on, CC 101 goes only to it, not to the input volume or the CC 102/81 target. A
switched-off WAH keeps tracking the pedal, so it starts where your foot is
when you switch it on. Until the pedal first moves after start-up,
and with **EXP OFF**, the WAH stays where its **PEDAL** control is set (a fixed
"cocked" wah). The pedal's position is not stored in presets, and moving the
pedal does not change the PEDAL control.

The pedal position (and the input volume) travels on its own light command to the audio processor,
not as a parameter write, so sweeping it costs almost nothing even on a full
chain.

**M-VAVE Chocolate Plus:** plug the expression pedal into the Chocolate Plus
EXP jack and set the expression output to **CC 101** on **channel 1**, heel
0 and toe 127, in the maker's CubeSuite app. If the WAH does not move at all,
reverse the expression **polarity** in CubeSuite: pedals are wired either way, and
a pedal wired the other way sends nothing until the polarity matches. The Frost website's Controller
page does not set up the expression input yet. Connect the Chocolate's USB
HOST port to the GP-5 as described below.

## Tap tempo and MIDI Clock

MIDI tap tempo is the **global tap tempo**: it always sets every tempo effect
in the chain, whatever the pedal's TAP TARGET is, and it works with the
footswitch TAP TEMPO setting ON or OFF.

Tap at least twice, 200–2,000 ms apart (30–300 BPM). Each high CC 104 message
is one tap; configure one message per press, with no extra high message on
release. A gap longer than two seconds starts a new tap pair.

The tapped beat sets every delay TIME/RATE in milliseconds to one note of
GLOBAL SETTINGS → TAP TEMPO → **TAP NOTE** (a quarter note by default, or a
dotted eighth or an eighth). Modulation RATE/SPEED controls in Hz (for example
TREM, H-TREM, VIBE, WARM, PHASE) run one cycle per that note. Each control is
clamped to its supported range; a BBD delay cannot exceed its 300 ms maximum.
The REVERSE reverb's TIME also follows the tap, halved until it fits its
100–650 ms so it stays on the beat.
Reverb decay, vibrato rise, envelope release and the ring modulator frequency
are not tempo targets.

The tap tempo settings can also be changed from a controller:

| Setting | CC | MIDI value |
|---|---|---|
| Footswitch TAP TEMPO | **109** | **0–63** OFF, **64–127** ON |
| TAP NOTE | **110** | **0** = 1/4, **1** = dotted 1/8, **2** = 1/8; other values are ignored |
| Footswitch TAP TARGET | **111** | **0–63** SELECTED, **64–127** GLOBAL |

These overrides are not saved: they replace the pedal's
GLOBAL SETTINGS → TAP TEMPO values until restart. The menu shows the value
in use; editing a setting there replaces its MIDI override and saves it with
the other settings. While following MIDI Clock, a new TAP NOTE applies at once.

For a clock source, send CC 108 = 127, then MIDI Clock. Frost accepts clock
with or without an initial Start message. It measures 24 intervals per beat
and updates effect rates when the measured beat changes by more than 2 ms.
A gap over 500 ms resets the measurement. Clock follows **tempo**, not waveform
phase; it does not restart LFO phase or synchronize delay tails sample by sample.
Busy edits are deferred. A recalled patch follows the latest clock tempo
after its load settles. Disable synchronization with CC 108 = 0.

## Scenes

A scene lets one button switch several effects together. Set its message to
**CC**, channel **1**, **CC number 106**. The MIDI value describes which blocks
should be on. You do not need to enter binary numbers. Add the values
for the blocks you want on: block 1 = 1, block 2 = 2, block 3 = 4,
block 4 = 8, block 5 = 16, block 6 = 32. The other blocks of 1–6 turn off;
blocks 7–9 keep their state.

For example, to turn on only blocks **1, 3 and 6**, add **1 + 4 + 32 = 37**.
Configure the button for **CC 106, value 37**. Blocks 2, 4 and 5 will turn off.

| CC 106 value | Scene |
|---|---|
| 0 | Blocks 1–6 off |
| 15 | Blocks 1–4 on, 5–6 off |
| 47 | Blocks 1–4 and 6 on, block 5 off |
| 63 | Every occupied block in positions 1–6 on |

Blocks 7–9 have their own scene: **CC 107**, with block 7 = 1, block 8 = 2,
block 9 = 4 (values 0–7). It leaves blocks 1–6 as they are. To set all nine
blocks, send CC 106 and CC 107 from the same button.

| CC 107 value | Scene |
|---|---|
| 0 | Blocks 7–9 off |
| 5 | Blocks 7 and 9 on, block 8 off |
| 7 | Blocks 7–9 on |

Empty blocks stay off. All enable targets of a scene change in one transaction,
with the normal effect bypass smoothing. Scenes preserve parameter values and
are not separately named/stored scene snapshots. Program these masks into your
controller's switches; save the resulting state as a normal preset if needed.

## Preset recall, busy operations and saving

Program Change ignores empty preset positions. Preset up/down stops at them, with an
empty chain, and wraps from 60 to 01. Recall uses one latest-request mailbox: if several recalls arrive
while busy, the newest replaces the queued request. A queued recall waits for
current storage/asset/editor work to finish. With the tuner open the preset loads silently, the tuner stays
open, and the preset plays when it closes. A manual
MIDI/website recall leaves the song card (LIST: SETLIST) for the chain to avoid automatic song-part recall.

Parameter, scene and individual switch messages received during startup,
preset loading or file transfers are ignored; resend after completion.
Tempo is retained for application when editing becomes available. Master
volume and global bypass requests are retained. No MIDI command saves a preset
or writes the MIDI configuration to flash. Live edits are lost on patch change
or power-off unless saved using the pedal's normal PRESETS → SAVE workflow.

For website patch changes, open **Presets → Load** beside the saved sound.
The page confirms replacement of edits made on that page and waits for the
pedal to finish loading. See the
[Website Guide](Website%20Guide.md).

## Connect a controller

1. Save your presets on the GP-5 first and start at low listening volume.
2. For **M-VAVE Chocolate Plus**, connect its **USB HOST** port to the GP-5
   USB port with a data cable and select its host operating mode. Power both
   devices as their manufacturers require. The Plus has a host interface;
   see the [manufacturer's product page](https://www.sincoaudio.com/product?id=chocolate-plus)
   for its manual. Its ordinary computer/data port is a different connection.
3. For a controller without USB host capability, connect both devices to a
   computer and route the controller's MIDI output to the GP-5 MIDI input in
   MIDI routing software. Alternatively use a compatible standalone USB MIDI
   host that routes the two devices. A passive USB hub alone does not route MIDI.
4. Configure the controller for standard **PC/CC messages on channel 1**.
   Use custom MIDI mode rather than a mode intended for another manufacturer's pedal.
5. Send PC 0 to recall saved preset 01. Some controller editors display that
   program as 1: check whether their numbering starts at 0 or 1.

Frost is a USB MIDI **device**, not a USB host. DIN/TRS MIDI controllers need
a host/bridge that routes USB MIDI to it. Frost receives BLE MIDI from a
connected client when SYSTEM → BLUETOOTH is ON. Direct Bluetooth pairing with the Chocolate Plus has not been verified;
stock Valeton pairing/SysEx instructions do not establish Frost compatibility.
USB MIDI receives cable 0, channel 1; BLE MIDI uses channel 1 too. Channel 16
carries [footswitch gestures](#footswitch-gestures-press-double-press-and-hold).
Other channels are ignored.
There is no MIDI learn, channel menu, outgoing MIDI clock or parameter feedback. Do not route the GP-5's own outgoing control messages back
to its input; that can create feedback.

### Check whether a Chocolate Plus footswitch setting survives unplugging

With the GP-5 disconnected, connect the Chocolate Plus to the computer in **U**
mode. In Frost Studio's **Controller** page, choose **Find controller**, select
the group you use, and choose **Write to controller** after editing. Studio
reads back each changed footswitch over USB. If a readback differs, the edit
stays marked so you can retry the write.

To check persistence, close the editor, unplug and power-cycle the Chocolate
Plus, then reconnect in **U** mode. Open the same editor and read the same
group in **Advanced Custom**. Compare footswitch B with A. If both settings
are still present but B behaves differently on the GP-5, check the active
group on the Chocolate Plus and capture the MIDI it sends with Frost Studio's
**diagnostic report**. If B has already reverted with the GP-5 disconnected,
report the Chocolate model, firmware and editor version, and whether A kept
its setting.

## Footswitch gestures: press, double press and hold

A controller can give each footswitch three actions: a **press**, a **double press**
(a second press within 0.4 s) and a **hold** (2 s). The website's **Controller** page
sets this up on an M-VAVE Chocolate Plus; any controller that can send several
messages per press can do the same. Frost recognises the gestures, so they work
on stage with the controller plugged straight into the GP-5.

The controller sends on **MIDI channel 16**: when a footswitch goes down, the twelve
bytes that describe its actions as CC 16 to 27, then **CC 28 = n** (footswitch
number 0 to 15); when it comes up, **CC 29 = n**. Nothing is stored in the pedal.
The twelve bytes are three actions (press, double press, hold) of four bytes each:

| Kind (first byte) | Then | Runs |
|---|---|---|
| 0 | — | nothing |
| 1 | CC, value | that CC on channel 1 |
| 2 | program | that program change (preset) |
| 3 | CC | a switch the pedal toggles from its own state: 105 tuner, 0 bypass all, 1 to 9 the effect at that chain position |
| 4 | CC, value A, value B | that CC with A and B in turn |
| 5 | — | the current preset's CTL effects, each switched the other way (as the GP-5's own footswitch in FOOTSWITCH CTL) |

A press runs at once when the footswitch has no double press and no hold. With a
hold it runs on release; with a double press, 0.4 s after release. A **tap tempo**
press (kind 1, CC 104) always runs on the press, so the tempo is exact; such a
footswitch has no double press. Other channels than 1 and 16 are still ignored.

A press that edits the chain or the view (the effect switches, tuner, CTL and
effect controls) waits while the pedal is busy, for example during a preset load,
and runs once it is idle. A switch (kinds 3 to 5) keeps its parity: pressed twice
while busy it leaves the effect as it was, three times it switches it once. A fixed
value (kind 1) runs once however often it was pressed.

### Two footswitches together

Two neighbouring footswitches pressed together (n and n+1, the second within
0.1 s of the first) run a fourth action instead of their own: A+B, B+C and C+D on a
four-switch controller. Footswitch n carries that pair's action, after its twelve
bytes and before its press: **CC 30 = value**, **CC 31 = value B** (each left out
when 0), then **CC 32+kind = CC or program** (kind 1 to 5, as in the table above).
A footswitch that belongs to a pair, its own or its left neighbour's, reports its
press as **CC 38 = n** instead of CC 28. Frost then waits 0.1 s for the neighbour
before running that footswitch's own press; a tap tempo still runs exactly 0.1 s
after every press, so its spacing is kept. A footswitch then sends at most 16
messages per press.

On the M-VAVE Chocolate Plus the Controller page offers **B+C** only: the
controller keeps A+B and C+D for itself (they change its group) and sends
nothing for them.

### Footswitch light colours

Also on channel 16, **CC 40 = LED ON colour** (0 to 10) and **CC 41 = LED OFF
colour** (0 to 4), in the order of GLOBAL SETTINGS → FOOTSWITCH → LED ON / LED OFF
(0 is MINT and DIM RED; the defaults are EFFECT, 10, and DARK, 1). The footswitch shows the colour at once;
Frost saves it with the global settings 1.5 s after the last change. The website's
Controller page uses them for its colour picker.

### Instrument (GTR / BASS)

Also on channel 16, **CC 45 = GLOBAL SETTINGS → AUDIO → INSTRUMENT**: **0–63** GTR
and **64–127** BASS, the INSTR that an effect starts with when it is added to a block.
Effects already in the chain or in presets keep their own INSTR. It is saved with
the global settings 1.5 s after the last change. The website sets it from the
INPUT end of the signal chain.

### The website's looper on the pedal

While the website's looper is in Loop or drum mode it sends, on channel 16,
**CC 42 = state** (0 off, 1 loop mode, 2 recording, 3 overdubbing, 4 playing,
5 counting in or waiting for the bar, 6 drum mode), **CC 43 = loop position**
(0 to 127) and **CC 44 = track + 4 × section**. The footswitch light shows the state
(blue, red, orange, green, flashing white, purple) and the screen shows a looper
view over the usual one: the state in large letters, the loop's progress, the
track and the section. Without a CC 42 for 2.5 s the pedal goes back to normal.

## Commands and limits

Only documented commands have a performance function. Notes, pitch bend and
active sensing are ignored. All CC numbers use Frost's custom mapping;
CC 112 and 114–127 are ignored. Rapid parameter changes are combined
into the latest desired value; the DSP may not apply every intermediate message.
A parameter that the addressed block does not have is ignored.

## Effect control lookup

Find the effect's label below; the [Effects list](Effects%20list.md) describes
each effect. **0, 1, 2… are parameter indices, not CC
numbers or MIDI values.** Use those indices with the block table above.
Ranges are pedal values; named choices appear in selection order.
For example, DELAY **2 MIX** is the third control, so use the **Param 2** row.

### Overdrive

| Effect label | Controls in order (pedal range or choices) |
|---|---|
| SCREAM | **0 DRIVE** (0–100); **1 TONE** (0–100); **2 LEVEL** (0–100); **3 MODEL** (CLASSIC / BRIGHT); **4 INSTR** (GTR / BASS) |
| BLUESY | **0 GAIN** (0–100); **1 TONE** (0–100); **2 LEVEL** (0–100); **3 INSTR** (GTR / BASS) |
| HORSE | **0 GAIN** (0–100); **1 TREBLE** (0–100); **2 OUTPUT** (0–100); **3 INSTR** (GTR / BASS) |
| BREAK | **0 GAIN** (0–100); **1 TONE** (0–100); **2 VOLUME** (0–100); **3 MODE** (OD / BOOST / DIST); **4 INSTR** (GTR / BASS) |
| OBSESS | **0 DRIVE** (0–100); **1 TONE** (0–100); **2 VOLUME** (0–100); **3 PEAK** (LP / HP); **4 INSTR** (GTR / BASS) |
| YELLOW | **0 DRIVE** (0–100); **1 TONE** (0–100); **2 LEVEL** (0–100); **3 INSTR** (GTR / BASS) |
| DRIVE | **0 GAIN** (0–100); **1 TONE** (0–100); **2 VOL** (0–100) |
| RANGER | **0 BOOST** (0–100); **1 RANGE** (0–100); **2 LEVEL** (0–100) |
| BOOST | **0 GAIN** (0–20 dB); **1 BRIGHT** (OFF / ON) |
| TAPESAT | **0 DRIVE** (0–100); **1 BIAS** (0–100); **2 TONE** (0–100); **3 MIX** (0–100); **4 LEVEL** (0–100) |
| CLEARDRV | **0 GAIN** (0–100); **1 BASS** (0–100); **2 TREBLE** (0–100); **3 LEVEL** (0–100); **4 MODE** (CLEAR / ASYM / RAY); **5 INSTR** (GTR / BASS) |
| BASSDRV | **0 PRESENCE** (0–100); **1 HIGH** (0–100); **2 MID** (0–100); **3 LOW** (0–100); **4 DRIVE** (0–100); **5 LEVEL** (0–100) |

### Distortion

| Effect label | Controls in order (pedal range or choices) |
|---|---|
| ORANGE | **0 DIST** (0–100); **1 TONE** (0–100); **2 LEVEL** (0–100) |
| MOUSE | **0 DIST** (0–100); **1 FILTER** (0–100); **2 VOLUME** (0–100); **3 CLIP** (STD / TURBO / DIRTY); **4 INSTR** (GTR / BASS) |
| PLUS | **0 DIST** (0–100); **1 OUTPUT** (0–100); **2 INSTR** (GTR / BASS) |
| MEGA | **0 DIST** (0–100); **1 LOW** (-15–15 dB); **2 MIDDLE** (-15–15 dB); **3 MID FREQ** (200–5000 hz); **4 HIGH** (-15–15 dB); **5 LEVEL** (0–100); **6 INSTR** (GTR / BASS) |
| SAW | **0 DIST** (0–100); **1 LOW** (0–100); **2 HIGH** (0–100); **3 LEVEL** (0–100); **4 INSTR** (GTR / BASS) |
| FACE | **0 FUZZ** (0–100); **1 VOL** (0–100); **2 BIAS** (0–100); **3 INSTR** (GTR / BASS) |
| BIG PI | **0 SUSTAIN** (0–100); **1 TONE** (0–100); **2 VOLUME** (0–100); **3 INSTR** (GTR / BASS) |
| BLAST | **0 GAIN** (0–100); **1 BASS** (0–100); **2 TREBLE** (0–100); **3 LEVEL** (0–100); **4 MODE** (BOOST / I / II); **5 INSTR** (GTR / BASS) |
| CLIPPER | **0 DRIVE** (0–100); **1 TONE** (0–100); **2 LEVEL** (0–100); **3 TYPE** (TANH / CLIP / HEAVY); **4 INSTR** (GTR / BASS) |
| OCTAVIA | **0 DRIVE** (0–100); **1 OCTAVE** (0–100); **2 TONE** (0–100); **3 LEVEL** (0–100); **4 INSTR** (GTR / BASS) |
| CRUSH | **0 BITS** (2–16); **1 RATE** (1–44.1 khz); **2 MIX** (0–100) |
| FRACTURE | **0 DRIVE** (0–100); **1 FRACTURE** (OFF / 1 / 2 / 3 / 4); **2 THRESH** (0–100); **3 TONE** (0–100); **4 MIX** (0–100); **5 LEVEL** (0–100) |

### Delay

| Effect label | Controls in order (pedal range or choices) |
|---|---|
| DIGI | **0 E.LEVEL** (0–100); **1 F.BACK** (0–100); **2 TIME** (13–800 ms); **3 HOLD** (OFF / ON); **4 FOOT** (BYPASS / HOLD); **5 TAIL** (OFF / ON) |
| BBD | **0 RATE** (20–300 ms); **1 ECHO** (0–100); **2 INTENS** (0–100); **3 TAIL** (OFF / ON) |
| DELAY | **0 TIME** (1–459 ms); **1 REPEAT** (0–100); **2 MIX** (0–100) |
| TAPE | **0 TIME** (20–800 ms); **1 REPEAT** (0–100); **2 MIX** (0–100); **3 WOW** (0–100); **4 AGE** (0–100); **5 DRIVE** (0–100); **6 TAIL** (OFF / ON); **7 QUALITY** (HQ / STD) |
| PING | **0 TIME** (20–400 ms); **1 F.BACK** (0–100); **2 E.LEVEL** (0–100); **3 WIDTH** (0–100); **4 TAIL** (OFF / ON) |
| DUALECHO | **0 TIME A** (20–915 ms); **1 TIME B** (20–915 ms); **2 FBACK A** (0–100); **3 FBACK B** (0–100); **4 TONE** (0–100); **5 MIX** (0–100); **6 TAIL** (OFF / ON); **7 QUALITY** (STD / HQ) |
| PITCHDLY | **0 TIME** (0–100); **1 REGEN** (0–100); **2 FREQ** (0–100); **3 RESO** (0–100); **4 PITCH** (0–100); **5 MIX** (0–100) |
| ANTDLY | **0 TIME** (40–150 ms); **1 LEVEL** (0–100); **2 REPEAT** (0–100); **3 TONE** (0–100) |
| GRAIN | **0 TIME** (20–918 ms); **1 SIZE** (20–200 ms); **2 DENSITY** (1 / 2 / 3); **3 PITCH** (0.5X / 1X / 2X / RND OCT); **4 REVERSE** (0–100); **5 SPRAY** (0–100); **6 FEEDBACK** (0–100); **7 QUALITY** (ECO / HQ); **8 MIX** (0–100) |

### Reverb

| Effect label | Controls in order (pedal range or choices) |
|---|---|
| SPACE | **0 MIX** (0–100); **1 TONE** (0–100); **2 TIME** (0–100); **3 MODE** (ROOM / HALL / PLATE / MOD); **4 TAIL** (OFF / ON) |
| SPRING | **0 DWELL** (0–100); **1 MIX** (0–100); **2 TONE** (0–100); **3 TAIL** (OFF / ON) |
| REVERB | **0 DECAY** (0–100); **1 TONE** (0–100); **2 MIX** (0–100); **3 QUALITY** (STD / HQ) |
| FREEZE | **0 HOLD** (OFF / ON); **1 RISE** (0–100); **2 FALL** (0–100); **3 TONE** (0–100); **4 LEVEL** (0–100); **5 FOOT** (BYPASS / LATCH / MOMENT); **6 STACK** (OFF / ON) |
| PAD | **0 HOLD** (OFF / ON); **1 RISE** (0–100); **2 FALL** (0–100); **3 TONE** (0–100); **4 LEVEL** (0–100); **5 FOOT** (BYPASS / LATCH / MOMENT); **6 STACK** (OFF / ON); **7 AUTO** (OFF / ON); **8 SWEEP** (0–100); **9 SPEED** (0–100) |
| REVERSE | **0 TIME** (100–650 ms); **1 SHAPE** (0–100); **2 MIX** (0–100); **3 TONE** (0–100); **4 QUALITY** (STD / HQ) |
| LOFI | **0 DECAY** (0–100); **1 WEAR** (0–100); **2 TONE** (0–100); **3 MIX** (0–100); **4 SIZE** (0–100); **5 TAIL** (OFF / ON); **6 QUALITY** (STD / HQ) |
| VERBITY2 | **0 SIZE** (0–100); **1 DECAY** (0–100); **2 TONE** (0–100); **3 MIX** (0–100); **4 TAIL** (OFF / ON); **5 QUALITY** (HQ / STD) |
| DUCKVERB | **0 DECAY** (0–100); **1 TONE** (0–100); **2 DUCK** (0–100); **3 RELEASE** (0–100); **4 MIX** (0–100); **5 TAIL** (OFF / ON) |
| CLEARCOAT | **0 SELECT** (0–16: 96 ROOM, 107 CLUB, 135 CLUB, 143 CLUB, 166 CLUB, 189 CLUB, 225 CLUB, 252 CLUB, 255 CLUB, 323 CLUB, 427 THTR, 470 THTR, 606 THTR, 643 THTR, 809 HALL, 984 HALL, 1541 HALL); **1 MIX** (0–100); **2 TAIL** (OFF / ON); **3 QUALITY** (STD / HQ) |
| SHIMMER | **0 DECAY** (0–100); **1 SHIMMER** (0–100); **2 MIX** (0–100); **3 TONE** (0–100); **4 SIZE** (0–100); **5 TAIL** (OFF / ON); **6 QUALITY** (STD / HQ) ; **7 CLOUD** (OFF / ON) |

### Modulation

| Effect label | Controls in order (pedal range or choices) |
|---|---|
| PHASE | **0 SPEED** (0.1–10 hz); **1 VOICE** (SCRIPT / BLOCK); **2 INSTR** (GTR / BASS) |
| WARM | **0 RATE** (0.1–8 hz); **1 DEPTH** (0–100); **2 MIX** (0–100, 50 = the classic blend); **3 INSTR** (GTR / BASS) |
| DOUBLER | **0 TIGHT** (0–100); **1 DETUNE** (0–100); **2 MIX** (0–100); **3 WIDTH** (0–100) |
| SLICER | **0 PATTERN** (HALF / QUARTER / EIGHTH / 16THS / GALLOP / REV GAL / OFFBEAT / TRESILLO / CLAVE / SYNCO / TRANCE / STUTTER); **1 RATE** (0.5–5 hz); **2 DEPTH** (0–100); **3 SHAPE** (0–100); **4 WIDTH** (0–100) |
| LADY | **0 RATE** (0.02–2 hz); **1 RANGE** (0–100); **2 COLOR** (0–100); **3 MATRIX** (OFF / ON); **4 INSTR** (GTR / BASS) |
| JET | **0 MANUAL** (0–100); **1 WIDTH** (0–100); **2 SPEED** (0.05–5 hz); **3 REGEN** (0–100); **4 INSTR** (GTR / BASS) |
| VIBE | **0 SPEED** (0.3–10 hz); **1 INTENS** (0–100); **2 MODE** (CHORUS / VIBRATO); **3 VOLUME** (0–100); **4 INSTR** (GTR / BASS) |
| WARBLE | **0 RATE** (0.1–10 hz); **1 DEPTH** (0–100); **2 RISE** (150–5000 ms); **3 MODE** (LATCH / UNLATCH); **4 INSTR** (GTR / BASS) |
| TREM | **0 RATE** (0.3–12 hz); **1 WAVE** (0–100); **2 DEPTH** (0–100) |
| H-TREM | **0 RATE** (0.3–12 hz); **1 DEPTH** (0–100); **2 LEVEL** (0–100) |
| ROTARY | **0 SPEED** (SLOW / FAST); **1 DEPTH** (0–100); **2 BALANCE** (0–100); **3 LEVEL** (0–100); **4 INSTR** (GTR / BASS) |
| RING | **0 FREQ** (20–2000 hz); **1 MIX** (0–100) |
| CHORUS | **0 RATE** (0.05–5 hz); **1 DEPTH** (0–100); **2 MIX** (0–100); **3 INSTR** (GTR / BASS) |
| FLANGE | **0 RATE** (0.05–5 hz); **1 DEPTH** (0–100); **2 RESO** (-100–100) |
| ENVWAH | **0 SENS** (0–100); **1 MANUAL** (0–100); **2 DECAY** (10–1000 ms); **3 MODE** (UP / DOWN / SHARP / HUMAN / TEMPO); **4 VOWEL 1** (A / E / I / O / U); **5 VOWEL 2** (A / E / I / O / U); **6 RATE** (0.25–5 hz); **7 MIX** (0–100); **8 INSTR** (GTR / BASS) |
| BASSWAH | **0 SENS** (0–100); **1 FREQ** (80–600 hz); **2 RES** (0–100); **3 DECAY** (40–600 ms); **4 BLEND** (0–100) |
| WAH | **0 PEDAL** (0–100, heel to toe); **1 Q** (0–100); **2 LEVEL** (0–100); **3 EXP** (OFF, ON); **4 INSTR** (GTR / BASS) |
| FOXY | **0 SPEED** (0.05–8 hz); **1 DEPTH** (0–100); **2 REGEN** (0–100); **3 STAGES** (6 STAGE / 10 STAGE); **4 MANUAL** (0–100); **5 MODE** (AUTO / MANUAL); **6 MIX** (0–100); **7 INSTR** (GTR / BASS) |
| STUTTER | **0 HOLD** (OFF / ON); **1 RATE** (0–100); **2 DUTY** (0–100); **3 SLEW** (0–100); **4 MODE** (STEADY / RAMP UP / RAMP DN); **5 FOOT** (BYPASS / LATCH / MOMENT) |
| TAPESTOP | **0 HOLD** (OFF / ON); **1 STOP** (40–1200 ms); **2 START** (0–1000 ms); **3 TONE** (0–100); **4 CURVE** (VINYL / LINEAR); **5 FOOT** (BYPASS / LATCH / MOMENT) |
| GLITCH | **0 HOLD** (OFF / ON); **1 SIZE** (8–90 ms); **2 PITCH** (0–100); **3 SLIP** (0–100); **4 MIX** (0–100); **5 FOOT** (BYPASS / LATCH / MOMENT) |
| AUTOPAN | **0 RATE** (0.05–10 hz); **1 DEPTH** (0–100); **2 PHASE** (0–100); **3 DRIFT** (0–100) |
| RICOCHET | **0 PITCH** (-2 OCT / -1 OCT / -5TH / +1 OCT / +2 OCT); **1 RISE** (20–1500 ms); **2 FALL** (20–1500 ms); **3 MIX** (0–100); **4 HOLD** (OFF / ON); **5 FOOT** (BYPASS / LATCH / MOMENT) |
| FILTRAMP | **0 SWEEP** (0–100); **1 RES** (0–100); **2 SPEED** (25–1200 ms); **3 MODE** (WAH / LOWPASS / HIGHPASS); **4 HOLD** (OFF / ON); **5 FOOT** (BYPASS / LATCH / MOMENT); **6 INSTR** (GTR / BASS) |
| FORMANT | **0 VOWEL** (0–100: A 0, E 25, I 50, O 75, U 100); **1 TARGET** (0–100); **2 GLIDE** (10–2000 ms); **3 RES** (0–100); **4 HOLD** (OFF / ON); **5 FOOT** (BYPASS / LATCH / MOMENT); **6 SHIFT** (-12–12 semitones); **7 MODE** (MORPH / ENGAGE / TOUCH); **8 MIX** (0–100); **9 LEVEL** (0–100) |
| STEPS | **0 STEPS** (4 / 8 / 16); **1 PATTERN** (RAMP UP / RAMP DN / TRIANGLE / OCTAVES / PULSE / ARP / STAIRS / TECHNO / FUNK / GALLOP / RANDOM / RND LOOP); **2 RATE** (0.50–5.00 Hz, beats a second); **3 FREQ** (0–100); **4 DEPTH** (0–100); **5 RESO** (0–100); **6 GLIDE** (0–100); **7 TYPE** (LOWPASS / BANDPASS); **8 MIX** (0–100) |
| HAVOC | **0 TIME** (20–85 ms); **1 CHAOS** (0–100); **2 TONE** (0–100); **3 TAIL** (0–100); **4 HOLD** (OFF / ON); **5 FOOT** (BYPASS / LATCH / MOMENT) |
| ENSEMBLE | **0 SPEED** (0–100); **1 DEPTH** (0–100); **2 MIX** (0–100); **3 INSTR** (GTR / BASS) |
| FLUTTER | **0 FLUTTER** (0–100); **1 SPEED** (0–100); **2 MIX** (0–100); **3 INSTR** (GTR / BASS) |

### Dynamics / Eq

| Effect label | Controls in order (pedal range or choices) |
|---|---|
| SQUASH | **0 OUTPUT** (0–100); **1 SENS** (0–100); **2 INSTR** (GTR / BASS) |
| BLEND | **0 SUSTAIN** (0–100); **1 LEVEL** (0–100); **2 BLEND** (0–100); **3 TONE** (0–100); **4 PICKUP** (SINGLE / HUMBKR / BASS) |
| EQ-9 | **0 62.5** (-15–15 dB); **1 125** (-15–15 dB); **2 250** (-15–15 dB); **3 500** (-15–15 dB); **4 1K** (-15–15 dB); **5 2K** (-15–15 dB); **6 4K** (-15–15 dB); **7 8K** (-15–15 dB); **8 16K** (-15–15 dB); **9 LEVEL** (-15–15 dB) |
| BASSEQ | **0 50** (-15–15 dB); **1 120** (-15–15 dB); **2 400** (-15–15 dB); **3 500** (-15–15 dB); **4 800** (-15–15 dB); **5 4.5K** (-15–15 dB); **6 10K** (-15–15 dB); **7 LEVEL** (-15–15 dB) |
| CALIEQ | **0 80** (-12–12 dB); **1 240** (-12–12 dB); **2 750** (-12–12 dB); **3 2.2K** (-12–12 dB); **4 6.6K** (-12–12 dB); **5 LEVEL** (-12–12 dB); **6 INSTR** (GTR / BASS) |
| NOISE | **0 THRESH** (0–100); **1 DECAY** (0–100); **2 MODE** (REDUCE / MUTE) |
| NOISEX | **0 THRESH** (0–100); **1 DECAY** (0–100); **2 DAMP** (0–100); **3 MODE** (REDUCE / GATE / MUTE) |
| MB-CMP | **0 LOW THR** (-60–0 dB); **1 MID THR** (-60–0 dB); **2 HI THR** (-60–0 dB); **3 RATIO** (1–10); **4 ATTACK** (1–100 ms); **5 RELEASE** (20–1000 ms); **6 MIX** (0–100); **7 LEVEL** (0–100) |
| SWELL | **0 ATTACK** (50–3000 ms); **1 SENS** (0–100); **2 LEVEL** (0–100) |
| OPTO | **0 PEAK** (0–100); **1 GAIN** (-6–18 dB); **2 MIX** (0–100); **3 WARMTH** (0–100); **4 INSTR** (GTR / BASS) |
| DEESS | **0 FREQ** (0–100); **1 THRESH** (0–100); **2 DEPTH** (0–100); **3 MODE** (SPLIT / WIDE) |
| EXCITER | **0 TUNE** (0–100); **1 DRIVE** (0–100); **2 MIX** (0–100); **3 MODE** (AIR / CRISP) |
| POINT | **0 POINT** (-100–100); **1 SPEED** (0–100); **2 LEVEL** (0–100) |
| GATELOPE | **0 THRESH** (0–100); **1 TREBLE** (0–100); **2 BASS** (0–100); **3 ATTACK** (0–100); **4 MIX** (0–100) |
| POWERSAG | **0 RANGE** (0–100); **1 SAG** (-100–100); **2 LEVEL** (0–100) |

### Utility / Cab

| Effect label | Controls in order (pedal range or choices) |
|---|---|
| GAIN | **0 GAIN** (-24–24 dB); **1 BRIGHT** (OFF / ON) |
| GATE | **0 THRESH** (0–100) |
| EQ | **0 BASS** (0–100); **1 MID** (0–100); **2 TREBLE** (0–100) |
| IR | **0 VOL** (0–100); **1 LOW CUT** (0–400 hz); **2 HIGH CUT** (1000–20000 hz) |
| HLPF | **0 HP FREQ** (20–18000 hz); **1 HP Q** (0.5–2); **2 LP FREQ** (20–18000 hz); **3 LP Q** (0.5–2); **4 HP SLOPE** (12 DB / 24 DB); **5 LP SLOPE** (12 DB / 24 DB) |
| LPF | **0 FREQ** (20–18000 hz); **1 Q** (0.5–2); **2 SLOPE** (12 DB / 24 DB) |
| ACOUST | **0 BODY** (0–100); **1 TOP** (0–100); **2 MODE** (STANDARD / JUMBO / PIEZO / ENHANCE); **3 MIX** (0–100); **4 LEVEL** (0–100) |
| LINESEL | **0 FX LEVEL** (0–150); **1 OUT LEVEL** (0–150) |
| RAINSEL | **0 DRY** (0–150); **1 WET** (0–150) |
| SPLIT | **0 AMP A** (0–150); **1 AMP B** (0–150); **2 WIDTH** (0–100) |

### Amp / Capture

| Effect label | Controls in order (pedal range or choices) |
|---|---|
| US-DLX | **0 GAIN** (0–100); **1 BASS** (0–100); **2 MID** (0–100); **3 TREBLE** (0–100); **4 BRIGHT** (0–100); **5 MASTER** (0–100); **6 LEVEL** (0–100) |
| US-DBL | **0 GAIN** (0–100); **1 BASS** (0–100); **2 MID** (0–100); **3 TREBLE** (0–100); **4 BRIGHT** (0–100); **5 MASTER** (0–100); **6 LEVEL** (0–100) |
| CHIME | **0 GAIN** (0–100); **1 BASS** (0–100); **2 MID** (0–100); **3 TREBLE** (0–100); **4 CUT** (0–100); **5 MASTER** (0–100); **6 LEVEL** (0–100) |
| JAZZ | **0 GAIN** (0–100); **1 BASS** (0–100); **2 MID** (0–100); **3 TREBLE** (0–100); **4 BRIGHT** (0–100); **5 MASTER** (0–100); **6 LEVEL** (0–100) |
| UK-800 | **0 GAIN** (0–100); **1 BASS** (0–100); **2 MID** (0–100); **3 TREBLE** (0–100); **4 PRESENCE** (0–100); **5 MASTER** (0–100); **6 LEVEL** (0–100) |
| CALI | **0 GAIN** (0–100); **1 BASS** (0–100); **2 MID** (0–100); **3 TREBLE** (0–100); **4 PRESENCE** (0–100); **5 MASTER** (0–100); **6 LEVEL** (0–100) |
| BROWN | **0 GAIN** (0–100); **1 BASS** (0–100); **2 MID** (0–100); **3 TREBLE** (0–100); **4 PRESENCE** (0–100); **5 MASTER** (0–100); **6 LEVEL** (0–100) |
| SL-100 | **0 MODE** (CLEAN / CLEAN BRT / CRUNCH / CRUNCH BRT / LEAD); **1 GAIN** (0–100); **2 BASS** (0–100); **3 MID** (0–100); **4 TREBLE** (0–100); **5 PRESENCE** (0–100); **6 MASTER** (0–100); **7 LEVEL** (0–100) |
| BASSAMP | **0 DRIVE** (0–100); **1 BLEND** (0–100); **2 BASS** (0–100); **3 MID** (0–100); **4 TREBLE** (0–100); **5 LEVEL** (0–100) |
| NAM | **0 MODEL** (0–30); **1 GAIN** (-12–12 dB); **2 LEVEL** (0–100); **3 BASS** (-12–12 dB); **4 MIDDLE** (-12–12 dB); **5 TREBLE** (-12–12 dB); **6 CAB VOL** (0–100); **7 LOW CUT** (0–400 hz); **8 HIGH CUT** (1000–20000 hz) |

NAM's CAB VOL, LOW CUT and HIGH CUT act only in a full preset of an earlier 48 kHz
build whose NAM still has a cab of its own. Otherwise use the IR block's controls.

### Pitch

| Effect label | Controls in order (pedal range or choices) |
|---|---|
| DROP | **0 DROP** (1/2 STEP / 1 STEP / 3/2 STEP / 2 STEP / 5/2 STEP / 3 STEP); **1 MIX** (0–100) |
| OCTAVE | **0 DRY** (0–100); **1 SUB OCT** (0–100); **2 OCT UP** (0–100) |
| SUBOCT | **0 DIRECT** (0–100); **1 OCT 1** (0–100); **2 OCT 2** (0–100); **3 TONE** (0–100) |
| BASS | **0 SUB** (0–100); **1 DRY** (0–100); **2 TONE** (0–100); **3 LEVEL** (0–100) |
| FREQOUT | **0 GAIN** (0–100); **1 ONSET** (0–100); **2 TYPE** (SUB / 1ST / 2ND / 3RD / 5TH / NAT LO / NAT HI); **3 DRY** (ON / OFF) |
| NASTY | **0 INTERVAL** (-12–12); **1 BEND** (-100–100); **2 GRIND** (0–100); **3 FEEDBACK** (0–100); **4 MIX** (0–100); **5 LEVEL** (0–100) |
| SYNTH | **0 WAVE** (SQR / SAW / PULSE / SINE / TRI); **1 OCTAVE** (-2 / -1 / 0 / +1); **2 CUTOFF** (0–100); **3 RESO** (0–100); **4 ENV** (0–100); **5 DECAY** (0–100); **6 GLIDE** (0–100); **7 MIX** (0–100); **8 LEVEL** (0–100) |
| WHAMMY | **0 INTERVAL** (OCT DN / 5TH DN / 4TH UP / 5TH UP / OCT UP / 2OCT UP / DIVE); **1 PEDAL** (0–100); **2 EXP** (OFF / ON); **3 MODE** (WHAMMY / DETUNE); **4 MIX** (0–100); **5 LEVEL** (0–100) |
| HARMNY | **0 KEY** (C / C# / D / D# / E / F / F# / G / G# / A / A# / B); **1 SCALE** (MAJ / MIN / DORIAN / MIXO / PENTA); **2 VOICE** (3RD UP / 5TH UP / 6TH UP / OCT UP / 3RD DN / OCT DN); **3 TRACK** (0–100); **4 MIX** (0–100); **5 LEVEL** (0–100) |

## Raw MIDI examples (advanced)

These are MIDI bytes (hex), not USB packets. MIDI routing tools and controller
editors normally construct USB packets themselves.

| Bytes | Meaning |
|---|---|
| `C0 00` | Load preset 01 |
| `B0 01 7F` / `B0 01 00` | Block 1 on / off |
| `B0 34 32` | Block 5 Parameter 2 to 50 (CC 52, value 50) |
| `B0 64 7F` | Full overall volume |
| `B0 68 7F` | One tap-tempo press |
| `B0 69 7F` / `B0 69 00` | Tuner on / off |
| `C0 64` / `C0 65` | Previous / next preset |
| `B0 6A 2F` | Scene mask 47 |
| `B0 00 7F` / `B0 00 00` | Global bypass on / off |
| `B0 6C 7F`, then `F8` ticks | Enable and receive MIDI Clock |
| `B0 6D 7F` / `B0 6D 00` | Footswitch tap tempo on / off |
| `B0 6E 01` | Tap note dotted 1/8 |
| `B0 6F 7F` / `B0 6F 00` | Footswitch tap target global / selected |

USB-MIDI examples on cable 0: PC 0 = `0C C0 00 00`, block 1 on =
`0B B0 01 7F`, clock = `0F F8 00 00`. Frost's website SysEx protocol remains
separate and works alongside these standard messages.

### Website protocol additions (developers)

These are payload bytes inside the existing GP-5 nibble/CRC SysEx framing,
not raw MIDI bytes to send directly. `web/pedal.js` builds the outer frame;
`web/live.js` implements recall and completion polling. Numbers below are hex.

| Payload | Reply payload |
|---|---|
| `7E 1C` | `7E 1C 01 current queued busy error bypass volume ready` |
| `7E 1D index` | `7E 1D accepted`; queue preset index 0–59, accepted = 0/1 |
| `7E 1E` | `7E 1E 01` followed by null-terminated `FROST_FW:` and semantic version |
| `7E 1F o0 … o8` | `7E 1F accepted`; reorders the live chain, `o[position]` = slot (a permutation of 0–8); settings stay with their blocks |
| `7E 20 index [name]` | `7E 20 accepted`; saves the live sound as preset index 0–59, with an optional name of 1–16 ASCII characters |
| `7E 20` | `7E 20 01 busy error current reason retries`; save status: poll until busy is zero; error non-zero means the save failed. Reason: 2 busy, 3 revision, 4 checksum (the sound changed while it was read back), 5 storage, 1 other; the read-back restarts up to 4 times before failing |
| `7E 22 i [w]` | Read-only. `7E 22 01 total(4) clock(4) kept first n w sysex(4) copied_at(4)`, then `n` entries of `ms(4) packet(4)`: the MIDI log (see below) |

The MIDI log is for the website's diagnostic report: the last 64 MIDI messages
that reached Frost before any filtering (USB from a computer or from a
controller on the USB HOST port, BLE), kept in RAM until the pedal is switched
off. `i` is the first entry to read (0 = the oldest kept); the reply carries up
to 8. `w` = 1 reads the copy the pedal keeps when the website sends its first
command after 10 seconds without one, i.e. what came before the website
connected; `w` = 0 or absent reads the live log. Multi-byte numbers are
little-endian: `total` counts every message logged so far, `kept` how many of
them can be read, `clock` the timing clock and other real-time bytes, which are
only counted, and `sysex` the SysEx packets, of which only the start of a
message that is not the website's is logged. `copied_at` is the time of the
copy in milliseconds, 0 before there is one. Each entry is the time in
milliseconds (bit 31 set: a footswitch action Frost ran itself) and the 4-byte
USB-MIDI packet as it arrived. The website's own command that made the copy is
not in it.

In status, current/queued are zero-based preset numbers; `FF` means none.
Busy covers preset recall and IR asset work. Error is the preset client's
error code (zero means no error); ready also requires the editor and global
settings to settle. Queue acceptance is not completion. Send a load once,
then poll until queued is `FF`, busy is zero, ready is one and current matches
the requested index. A lost reply does not authorize retrying a recall: the
first request may already have loaded the sound. The website does not retry it.

If a command has no effect, check channel 1, controller custom mode, USB host
routing, preset existence, block order and whether the pedal is busy. Stop
other routed MIDI sources before investigating unexpected changes.
