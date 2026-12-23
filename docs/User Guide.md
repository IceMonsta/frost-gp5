<p align="center"><img src="../assets/branding/frost_logo.webp" alt="GP-5 Frost" width="340"></p>

# Frost for Valeton GP-5 — User Guide

Website: [Frost GP-5 Studio](https://freelender.github.io/frost-gp5/)

Frost provides a nine-slot signal chain, amp heads, native NAM captures,
cabinet IRs, editable presets, a tuner, and songs/setlist navigation. Once your
sounds and setlist are saved, the pedal works without the website connected.

The release firmware includes **USB audio and Bluetooth MIDI** alongside all
effect, preset and IR changes; see the [build guide](Build%20Firmware.md).
It adds stereo 16-bit recording/playback at 48 kHz and BLE MIDI control.
Short device checks cover USB recording/playback and BLE MIDI reception.
USB audio/BLE remains experimental; long-session stability and heavy-chain load
still need qualification. Bluetooth phone-audio streaming is not implemented.

## 1. Get started

Install the supplied firmware using the [Installation Guide](Installation%20Guide.MD). Connect your
guitar and normal audio output, starting with a low output volume. USB is used
by the website for pedal control and file transfers; listen through the pedal's
normal audio output and your headphones, interface, amplifier or powered speaker.

For website editing, use desktop Chrome, Edge or Opera. Open the website, connect the
powered GP-5 using a USB data cable, and click **Connect GP-5**. Allow MIDI,
including SysEx messages, when the browser asks. Close other pedal editors or
browser tabs using the device.

**Try the demo** lets you explore the live editor without changing a pedal.

### USB audio and BLE MIDI

Frost enumerates as **GP-5 Open FW** for USB audio and MIDI. Select
48,000 Hz / 16-bit stereo in the computer's recording/playback application.
The recording contains Frost's finished stereo effects output, before the
listening volume. Computer playback is mixed into the pedal outputs after
the effects; it does not feed back into the recording. Leave headroom in
patches: recording clips above digital full scale even with a low volume knob.

To record a clean guitar together with your sound, set **GLOBAL SETTINGS → AUDIO →
REC** to **WET+DRY**: the left channel carries the finished effects in mono and the
right channel the dry guitar as it enters the pedal, before INPUT and the effects, in
time with each other. Record the GP-5 as a stereo track and split it, or make one mono
track for each input, then re-amp or mix the dry one. What you hear from the pedal does
not change. Set it back to **STEREO** (default) for a normal recording and for the
website's Looper, which would otherwise loop the dry guitar on one side.

Bluetooth advertises as **Frost** with the BLE MIDI service. Connect through
a BLE MIDI client; normal Bluetooth audio pairing is not the MIDI connection.
Use the same CC/program-change mappings as USB. Firmware updates remain USB-only.
In **GLOBAL SETTINGS → SYSTEM → BLUETOOTH**, choose **ON** (default) or
**OFF**. OFF stops advertising, disconnects the BLE MIDI client and clears
queued Bluetooth MIDI; USB MIDI and USB audio continue. ON resumes advertising
without a restart. Leave settings with BACK to save the choice across restarts.
This switch controls BLE MIDI; Bluetooth music playback from a phone is not
implemented in Frost.

For DAW monitoring, open **GLOBAL SETTINGS → AUDIO → DIRECT MONITORING**.
Choose **OFF** to hear only the computer's USB playback, including your VST
processing. **ON** (default) mixes the pedal's direct sound with USB playback.
Recording continues in either mode. Leave Global Settings with BACK to save
the preference across restarts; it applies to every preset. Without an open
USB playback stream, the pedal's direct sound remains audible.

Windows DAW/backend compatibility is still under test. WASAPI Exclusive
failures have been reported, and DirectSound can add substantial monitoring
latency. Selecting 48,000 Hz alone does not establish low-latency operation;
verify the full input/VST/output path in your own DAW.

The source utility `tools/probe_media.py --stage STAGE --direct off` (or
`--direct on`) can temporarily override the setting until restart or a menu
edit. It does not save the override.

## 2. Pedal controls

| Control | Normal use |
|---|---|
| PARA turn | Select a block, menu row, preset or song, depending on the screen |
| PARA short press | Open the selection or enter/leave a value edit |
| PARA hold on a home screen | Open Global settings |
| Footswitch tap on a home screen | Bypass the selected block (or toggle assigned effects in CTL mode, or swap two presets in A/B mode), advance a preset, or advance a setlist part, depending on the home screen. The block switches when you lift your foot |
| Footswitch tap in a menu | Go back one level (same as **BACK**) |
| Footswitch hold on a home screen | FOOTSWITCH → **HOLD** chooses: **TUNER** (default) opens the tuner; **BACK** goes one step back in the LIST: the previous preset, or the previous song part when LIST is SETLIST. The same on the chain, Stomp and the LIST screen. With TAP TEMPO → TAP TEMPO ON, on a tempo effect (Chain or Stomp view): a tap sets the tempo and a hold switches the effect on/off |

In parameter menus, turn to select a row, press to edit it, turn to change its
value, then press again to leave the value edit. Use **BACK** or tap the
footswitch to return one level. A parameter value is kept as you turned it;
an unconfirmed effect, POSITION, CAB or REMOVE choice is cancelled. In Global
settings the footswitch leaves a value edit, and from the settings list it
saves and returns home like **BACK**. Use the block menu's **POWER** row to
switch the effect on or off, or use the footswitch on its home screen. Save the
preset to keep the on/off state.
Some effects have their own momentary footswitch behavior on home screens.

<table><tr>
<td align="center"><img src="../assets/docs/screen-block-knob.png" alt="PARA press opens the block menu; turn to a knob" width="330"><br><sub>PARA press opens the block menu; turn to a knob</sub></td>
<td align="center"><img src="../assets/docs/screen-block-value.png" alt="Press again: edit the value (blue)" width="330"><br><sub>Press again: edit the value (blue)</sub></td>
</tr></table>

### Control several effects with CTL

In GLOBAL SETTINGS → FOOTSWITCH → **FOOTSW**, choose **BLOCK** (default),
**CTL** or **A/B** (next section). BLOCK keeps the usual selected-block footswitch behavior. CTL lets a
footswitch tap on the chain toggle several effects in the current preset; on
STOMP the footswitch always switches the selected block.

Open each effect with PARA, select **CTL**, press to edit, choose **ON** or
**OFF**, and press to confirm. Every effect starts with CTL **OFF**, including
effects in older presets. Save the preset to keep its assignments. Assignments
stay with a block when reordered; a replacement effect starts with CTL OFF.

In CTL mode, a short tap toggles each assigned effect from its current state:
on becomes off, and off becomes on. For example, an enabled drive and bypassed
delay exchange states together; another tap restores them. Unassigned effects
keep their state. An empty CTL group does nothing. Loading a preset restores
its saved on/off states and assignments. The footswitch light is on when any
assigned effect is on.

CTL takes priority over footswitch tap tempo and the selected effect's
momentary footswitch modes on the chain. A hold opens the tuner (or goes back,
with HOLD = BACK) without toggling the group. Preset and Setlist screens keep their navigation gestures,
and the footswitch still goes back in menus. MIDI tempo controls remain available.

### Swap two presets with A/B

With FOOTSW set to **A/B**, a tap on the chain loads the preset you had before
the current one, and the next tap brings the current one back: for example a
clean and a lead sound. It does not matter how you loaded them (PARA, MIDI or
the website): the pair is always the last two, and the pedal remembers it when
you switch it off. With no previous preset yet, the first tap goes to the next
stored preset. Empty slots you pass on the way do not count. The footswitch light shows which side you are on: the LED ON
colour on the lower-numbered preset of the pair (A), the LED OFF colour on the
other one (B). As with any preset change, knob changes you did not save are
lost. A hold keeps its FOOTSWITCH → HOLD function.

### Tap tempo with the footswitch

Tap tempo is **off** by default: the footswitch then works as described above.
Turn it on in GLOBAL SETTINGS → TAP TEMPO → **TAP TEMPO**. That menu also holds
TAP NOTE, TAP TARGET and TEMPO LIGHT (see [section 8](#8-global-settings-and-tuner)).

Tempo effects are the delays (DIGI, BBD, DELAY, TAPE, PING, DUALECHO: a tap sets its TIME A only) and the modulation
effects with a rate in Hz (for example TREM, H-TREM, VIBE, WARM, PHASE, SLICER), and
the REVERSE reverb (a tap sets its TIME). With one of them selected on the Chain or Stomp screen:

- **Tap** the footswitch on the beat. The first tap opens the full-screen
  **TAP TEMPO** display with the effect's current tempo in BPM and time in ms; from the second
  tap on it shows the tapped tempo. Taps never switch the effect. The display
  closes 2.5 seconds after the last tap.
- **Press and hold** the footswitch (about half a second) to switch the effect
  on or off. On a tempo effect the hold does not open the tuner or go back.

<p align="center"><img src="../assets/docs/screen-tap-tempo.png" alt="TAP TEMPO screen: four taps at 120 BPM set a 500 ms delay" width="330"><br><sub>TAP TEMPO screen: four taps at 120 BPM set a 500 ms delay</sub></p>

The tempo is the average of your last taps (30–300 BPM); a very different tap
starts a new average, and a pause over 2 seconds starts over. GLOBAL SETTINGS
→ TAP TEMPO → **TAP NOTE** chooses what a delay repeats on: a quarter note, a
dotted eighth or an eighth. Modulation runs one cycle per that note. Values
outside an effect's range are clamped (BBD reaches at most 300 ms). The tapped
value is a normal edit: save the preset to keep it.

**TAP TARGET** chooses which effects a tap sets:

- **SELECTED** (default): only the selected effect.
- **GLOBAL**: every tempo effect in the chain at once, for example a delay
  and a tremolo together. The screen then reads **GLOBAL TAP**.

<p align="center"><img src="../assets/docs/screen-tap-tempo-global.png" alt="GLOBAL TAP screen: 120 BPM sets every tempo effect" width="330"><br><sub>GLOBAL TAP screen: 120 BPM sets every tempo effect</sub></p>

In both modes you tap with a tempo effect selected, and a hold switches only
the selected effect on or off. With a non-tempo block selected, the footswitch
works as usual. A MIDI controller can also tap the global tempo; see
[Tap tempo and MIDI Clock](MIDI%20Command.md#tap-tempo-and-midi-clock).

While a tempo effect is on, the footswitch light flashes **yellow** on the
beat: on its usual FOOTSWITCH → LED ON colour, or on blue while the TAP TEMPO
screen is open. An effect that is off keeps its LED OFF colour. GLOBAL SETTINGS → TAP TEMPO → **TEMPO LIGHT**
turns the flashing off. On any other effect the footswitch works as usual (a
press switches it, a hold opens the tuner or goes back, as FOOTSWITCH → HOLD sets);
select a non-tempo block first to use the hold.
DIGI with FOOT=HOLD, WARBLE with MODE=UNLATCH and FREEZE with FOOT=LATCH or
MOMENT (and the momentary effects) keep their own footswitch behavior.

### Choose a home screen

The home screen is **CHAIN** or **STOMP**. Before block 1 of the chain, there is the LIST screen. The LIST screen
shows the current preset or the current song. For all the screens, refer to [Pedal Screens](Pedal%20Screens.md).

1. Push and hold PARA on a home screen. GLOBAL SETTINGS opens.
2. Select **DISPLAY** and push PARA.
3. Select **HOME**, push PARA, select **CHAIN** or **STOMP**, then push PARA.
4. Select **LIST**, push PARA, select **PRESETS** or **SETLIST**, then push PARA.
5. Select **BACK** two times to save and go back.

| Screen | Turn PARA | Push PARA | Push the footswitch |
|---|---|---|---|
| CHAIN | Select a block | Open the block menu | Switch the selected block (or the CTL group) |
| STOMP | Select a block, shown large | Open the block menu | Switch the selected block |
| LIST: PRESETS | Go back to the blocks | Open the preset list | Load the next preset |
| LIST: SETLIST | Go back to the blocks | Go to the next song | Go to the next part |

To open the LIST screen, turn PARA back from block 1, or forward from the last block.

<table><tr>
<td align="center"><img src="../assets/docs/screen-chain-medium.png" alt="CHAIN" width="330"><br><sub>CHAIN: filled blocks are on, outlined blocks are off</sub></td>
<td align="center"><img src="../assets/docs/screen-stomp.png" alt="STOMP" width="330"><br><sub>STOMP: the selected block, large</sub></td>
</tr><tr>
<td align="center"><img src="../assets/docs/screen-list-preset.png" alt="LIST: PRESETS" width="330"><br><sub>LIST: PRESETS: number, DSP load and name (* = edited)</sub></td>
<td align="center"><img src="../assets/docs/screen-list-song.png" alt="LIST: SETLIST" width="330"><br><sub>LIST: SETLIST: the song in a band, the part below it</sub></td>
</tr></table>

## 3. Build and edit a sound

The signal runs from input through slots 1–9 to output. Empty slots do not
process the sound. One typical electric-guitar chain is:

**Compressor → Overdrive → Amp head → IR → Delay → Reverb**

On the pedal, select a block and press PARA. The block menu opens on the
effect: press PARA again to choose another effect. Turn on to its knobs, which
control its sound, then **POSITION** to move it in the signal order and
**REMOVE** to clear it after confirmation (**SURE**). The screens are in
[Pedal Screens](Pedal%20Screens.md#5-the-block-menu).

On the website, open **Editor**, select a block, and use its inspector to
change the effect, bypass state and available parameters. **Replace effect**
opens the Effects library; an empty block shows **Add Effect**. Changes affect
the sound immediately, but they are **not saved to a preset** until you use
**Save to slot** or **Save as…** in the Editor or save on the pedal itself. Selecting another
preset or switching off discards unsaved edits. The selector above the chain
shows the current preset; its arrows load the previous/next saved preset,
and clicking its name opens preset search.

<p align="center"><img src="../assets/docs/website-live-editor.webp" alt="Editor with preset 01 GLASSY CLEAN, a nine-block chain with three empty blocks, and the NAM block selected with MODEL 01 CLEAN CAPTURE" width="760"><br><sub>Website Editor (simulated pedal with made-up names)</sub></p>

There are nine slots, but processing capacity depends on the effects chosen.
An amp with several lighter effects fits; nine heavy effects together do not,
and long nine-block chains are still being checked on the pedal. Two amps can play
at once (see [Two amps with SPLIT](#two-amps-with-split)). A chain over the limit is refused. If a chain overloads, simplify it or
select a lighter preset.

Effects also share a fixed amount of effect memory on the audio processor.
Most chains fit, but several of the largest effects together (OBSESS, OCTAVE, an amp head, ENVWAH, MOUSE) may not. The pedal then refuses the change
and shows **CHAIN TOO BIG**: the previous chain keeps playing, and a preset
that does not fit is not loaded. Replace one of the larger effects.

The pedal also estimates the processing load of a chain before it plays, from
costs measured for each effect while playing guitar. A chain estimated above
about 83% of the DSP is refused with **DSP LIMIT**, so it does not overload,
crackle or mute. The rest is kept for the work around the effects and for
knob edits: on a fuller chain, turning a knob could make the cabinet IR drop out. The heaviest effects are
REVERB (about 23% in STD, the default, or 38% in HQ), OCTAVE (about 38%), WHAMMY and HARMNY (see below),
the UK-800, CALI and BROWN heads (about 28%).
Some effects cost more or less by one of their settings: SPACE by MODE (ROOM and HALL about 17%, PLATE 19%, MOD 23%),
WHAMMY by INTERVAL (OCT UP, the default, about 36%, 2OCT UP 47%, the others 23 to 27%), HARMNY by VOICE (3RD UP, the
default, about 37%, 5TH UP 42%, 6TH UP and OCT UP 46 to 47%, the lower voices 34%) and others by QUALITY (REVERSE STD, the
default, about 6% against HQ's 11%; TAPE HQ, the default, about 10% against STD's 7%). Changing such a setting to a
costlier one on a full chain is refused with DSP LIMIT and the old setting keeps
playing. Both refusals appear as a popup for about 2.5 seconds.

### Delay and reverb tails

DIGI, BBD, TAPE, PING, DUALECHO, SPACE and SPRING have a **TAIL** setting (OFF by default).
TAPE also has a **QUALITY** switch after TAIL: HQ (the default, the sound TAPE always had) or
STD, a darker, vintage tape for about two thirds of the DSP; switching it restarts the tape
empty.

- **TAIL OFF:** switching the effect off fades it out within a few
  milliseconds. While it is off it uses no DSP, and when you switch it on
  again it starts fresh, without echoes of what you played meanwhile.
- **TAIL ON:** switching the effect off stops feeding it your playing, but the
  echoes or reverb already in it keep ringing out naturally. Once the tail has
  died away, the effect rests and uses no DSP.

TAIL is saved with the preset. The generic DELAY and REVERB behave as TAIL OFF.
On a preset change, tails are cut and the output fades through a silent gap.

### A delay beside a reverb that uses the delay memory

SHIMMER, FREEZE, REVERSE, LOFI, VERBITY2, DUCKVERB, CLEARCOAT and PITCHDLY use the
delay memory, which holds one effect. One **DIGI, TAPE, BBD or PING** can still share
the chain with one of them: the delay plays in the part of the memory the other
effect leaves free, so its longest TIME depends on that effect:

| Beside | Longest TIME (DIGI, TAPE) |
|---|---|
| DUCKVERB | about 750 ms |
| LOFI, REVERSE in QUALITY STD | about 575 ms |
| VERBITY2 / CLEARCOAT in QUALITY STD | about 555 / 480 ms |
| SHIMMER in QUALITY STD | about 280 ms |
| REVERSE in QUALITY HQ, PITCHDLY | about 235 ms |
| FREEZE | about 185 ms |
| SHIMMER in QUALITY HQ | about 150 ms |
| CLEARCOAT / VERBITY2 in QUALITY HQ | about 39 / 65 ms |

PING's longest TIME is half of these (its memory holds two hops), BBD
keeps its full 300 ms beside DUCKVERB, LOFI, SHIMMER STD, REVERSE STD and the STD reverbs, and TAPE in QUALITY
STD reaches twice the time. TIME keeps its full range and its stored value: when it
is set past the room, the screen shows the longest time with MAX (for example
152MAX) and the delay plays that; with the other effect removed it plays the stored
time again. A tap tempo that does not fit is halved (a quarter becomes an eighth) so
the echoes stay on the beat. Switching VERBITY2, CLEARCOAT, SHIMMER or REVERSE between STD and HQ
changes the room and restarts the delay empty, and the effect itself starts empty when a
delay joins or leaves it. ANT DELAY cannot join such a pair,
and two delays still do not share the memory. A block the pedal refuses for this
shows **MEMORY IN USE** with the block in the way (SHARES WITH SHIMMER).

**DUCKVERB** can also move to the reverb memory. When no REVERB, SPACE or SPRING is in
the chain, a DUCKVERB beside another effect that uses the delay memory plays from the
reverb memory instead, with the same sound, so it fits beside DELAY, SHIMMER, FREEZE,
LOFI, VERBITY2, CLEARCOAT and the others, and beside a pair such as SHIMMER and DIGI.
It starts empty (about 12 ms of dry) when it moves. With DIGI, TAPE, BBD or PING alone it
stays in the delay memory as before. Adding REVERB, SPACE or SPRING to such a chain is
refused with MEMORY IN USE (SHARES WITH DUCKVERB), because DUCKVERB needs that memory.

Only a delay and a reverb that share the memory load the larger code that lets
them share it (BBD, TAPE, PING, CLEARCOAT, VERBITY2, SHIMMER and REVERSE have two sizes),
and only a DUCKVERB on the reverb memory loads its larger code. Any other chain
loads the smaller code these effects had before, so every chain that fitted the
pedal's effect memory before still fits it.

### Shimmer

**SHIMMER** (REVERB) is a shimmer reverb: a smooth, slowly moving plate whose
tail climbs an octave each time it goes round, so a held chord blooms into a
soft, glassy pad over the reverb.
**DECAY** sets how long the tail rings (most of the knob is long, pad-like tails),
**SHIMMER** how much octave grows inside the tail (0 = a plain plate; turning it up
feeds more octave back into the reverb, so it climbs octave by octave while the
plain reverb stays the body, with a soft halo of the octave on top), **MIX** the balance between
the guitar and the reverb (100 = reverb only), **TONE** how bright the tail stays (lower keeps the rising octaves
soft), **SIZE** the size of the room. It uses the delay memory: DELAY cannot
share a chain with it, and DIGI, TAPE, BBD or PING can, with TIME up to about 280 ms (150 ms in QUALITY HQ)
(see A delay beside a reverb that uses the delay memory; ANT DELAY, a short
slapback, fits beside it too); it costs about 1.5 times
TAPE's DSP. It starts about 23 ms after you switch it on (it clears its memory first). The octave
runs at twice the tank's rate, so the shimmer reaches up to 9 kHz (TONE sets how high).
With OUTPUT MODE on STEREO the two halves of the tank and the octave's two grains are
spread left and right; left plus right is exactly the mono sound, so a mono amp loses
nothing. In STEREO it costs about 1.8 times TAPE's DSP.
**QUALITY** STD (default) or HQ: HQ reads the octave in grains twice as long (372 ms), so
it crossfades half as often: a steadier, cleaner octave with fewer seams, for barely more
DSP than STD (about 2% more). Changing
it clears the reverb (about 23 ms of silence in the tail), and an HQ change that would not
fit the chain is refused like a costlier SPACE MODE.
**CLOUD** OFF (default) or ON: ON turns the octave off and makes the reverb a cloud: the
tank's movement goes deeper and its output is diffused once more, so the echoes blur into
a soft, slowly drifting wash with no pitch climbing. With CLOUD on, **SHIMMER** sets how
far the cloud drifts (0 = a gentle movement, 100 = a deep, chorus-like swirl). Presets
saved before CLOUD existed load with CLOUD OFF and sound exactly as before. Changing it
clears the reverb like QUALITY (about 23 ms of silence in the tail). The lists show it as
SHIM CLOUD, the website as SHIMMER CLOUD REVERB; its short name (presets, MIDI) is still
SHIMMER.

### Freeze

**FREEZE** (REVERB) holds a moment of your playing as a pad. Play a chord and
set **HOLD** to ON: a tenth of a second later (so the pick attack is left out)
the sound is frozen as a smooth, sustained pad, and you keep playing over it
(your guitar always passes at full level).
Set **HOLD** to OFF to let the pad go. **RISE** is how fast the pad comes in
(10 ms to 2 s) and **FALL** how fast it goes when you release it (20 ms to
4 s). **TONE** darkens the pad so it sits under a clean guitar (higher is
brighter), and **LEVEL** sets the pad's volume. If you set HOLD to ON again
while the last pad is still fading, the new pad takes its place. With the
STEREO output the pad spreads left and right.

**STACK** ON keeps the pad that is still sounding inside the next freeze, so
you can build a chord a note at a time: freeze a note, play the next one and
freeze again while the first is still heard (a high FALL gives you time).

**FOOT** sets what the footswitch does while FREEZE is the selected block on
the CHAIN or STOMP screen:

| FOOT | Footswitch |
|---|---|
| BYPASS | The usual tap: switches FREEZE on and off (a hold opens the tuner or goes back, as FOOTSWITCH → HOLD sets) |
| LATCH (default) | A press sets HOLD to ON, the next press sets it to OFF, however long you hold it. The footswitch does not open the tuner or go back |
| MOMENT | HOLD is ON while you keep the footswitch down and OFF when you let go (the hold does nothing else) |

With LATCH or MOMENT, freezing a FREEZE that is switched off also switches it
on, and the footswitch light is on while the pad is held. CTL mode (GLOBAL
SETTINGS → FOOTSWITCH → FOOTSW = CTL) takes priority on the CHAIN screen.
FREEZE uses the delay memory, so it cannot share a chain with SHIMMER or
DELAY; DIGI, TAPE, BBD or PING can share it, with TIME up to about 200 ms.

### Synth pad

**PAD** (REVERB, SYNTH PAD) is FREEZE's pad with two more ideas, for synth
pad sounds. It has the same HOLD, RISE, FALL, TONE, LEVEL, FOOT and STACK
controls as FREEZE, and runs at half rate (22 kHz), so it costs less and its
pad is a little darker.

- **AUTO** ON (the default) makes a new pad from every note you pick: a tenth
  of a second after the attack the pad changes to the new note, with a
  crossfade from the last one. Play slow single notes or chords and the pad
  follows you, with no footswitch. Set **HOLD** to ON to keep the pad that is
  sounding while you play something else over it.
- **SWEEP** moves a resonant filter over the pad, from 3 kHz down to five
  octaves lower at 100, and **SPEED** sets how fast (0.05 to 5 Hz). SWEEP 0 is
  no filter.

PAD uses the delay memory too, so it cannot share a chain with a delay,
SHIMMER or FREEZE.

### Momentary effects: stutter, tape stop and glitch

**STUTTER**, **TAPE STOP** and **GLITCH** (MODULATION) act while **HOLD** is
ON and leave the guitar untouched while it is OFF. **FOOT** works as on
FREEZE, with **MOMENT** as the default: select the block and keep the
footswitch down to hear the effect, let go to come back. LATCH makes one tap
start it and the next one stop it, however long you keep it down; BYPASS is
the usual on/off tap. With LATCH or MOMENT the footswitch never opens the
tuner or goes back while this block is selected: select another block, or use
MIDI, to tune. A preset
saved with HOLD ON loads idle until HOLD goes OFF and ON again.

**STUTTER** cuts the signal in a rhythm. **RATE** goes from 2 to 32 cuts a
second, **DUTY** is the open part of each cut (0 = a killswitch: silence while
you hold it), **SLEW** softens the edges (0.5 to 15 ms) and **MODE** keeps the
rate steady or moves it during the first 1.2 seconds (RAMP UP from half to two
and a half times RATE, RAMP DN from twice to about a third).

**TAPE STOP** brakes what you play like a tape or a turntable losing power.
**STOP** is the time to a full stop (40 to 1200 ms), **START** the time to
spin back up when you let go (under 40 ms = straight back to the guitar),
**TONE** how dark it gets as it slows, and **CURVE** VINYL (a platter) or
LINEAR. It uses the delay memory, so it cannot share a chain with a delay,
SHIMMER, FREEZE or another effect that uses it.

**GLITCH** repeats the last bit you played. **SIZE** is the length of the
loop (8 to 90 ms), **PITCH** its speed (50 = as played, 0 an octave down, 100
an octave up), **SLIP** makes the loop wander through the last tenth of a
second, and **MIX** at 100 replaces the guitar with the loop. It uses one of
the modulation memories, so it can sit in the same chain as a delay.

**PITCH DIVE** (RICOCHET) bends what you play to **PITCH** (two octaves or one
octave down, a fifth down, one or two octaves up) in **RISE** ms while held and
back in **FALL** ms when you let go; **MIX** blends it with the guitar. It uses
a modulation memory.

**FILTER RAMP** (FILTRAMP) is a wah you hold instead of rocking: the filter
travels to **SWEEP** in **SPEED** ms, with **RES** setting how sharp it is and
**MODE** WAH, LOWPASS (sweeps down) or HIGHPASS.

**HAVOC** feeds what you play back into itself until it runs away, a noise wash
that keeps growing while held. **TIME** is the loop length (20 to 90 ms),
**CHAOS** how wild it gets, **TONE** its brightness and **TAIL** how long it
rings out after you let go. It uses the delay memory, so it cannot share a
chain with a delay, TAPE STOP or another effect that uses it.

**FORMANT** (VOWEL FILTER) makes the guitar talk: three resonant filters at
the formants of a sung vowel. **VOWEL** and **TARGET** pick two vowels on the
same scale (A at 0, E at 25, I at 50, O at 75, U at 100, and every point in
between is a blend), and while HOLD is ON the sound glides from VOWEL to
TARGET in **GLIDE** ms (10 to 2000), then back when you let go. **RES** sets
how sharp the vowels are, **SHIFT** moves every formant up or down by up to
an octave (a smaller or larger mouth), **MIX** 100 is only the vowel and
**LEVEL** 50 is unity. **MODE** chooses how it plays:

| MODE | What it does |
|---|---|
| MORPH (default) | Always on: you hear VOWEL, and holding glides to TARGET |
| ENGAGE | The guitar is untouched until you hold; then the vowel fades in and glides to TARGET, and fades out when you let go |
| TOUCH | Picking harder moves toward TARGET, like an envelope filter; holding goes all the way to TARGET |

FOOT works as on the other momentary effects (MOMENT by default, LATCH or
BYPASS). A tone that is mostly its fundamental, like a neck pickup played
clean, sounds a little quieter through it, since no vowel has a formant that
low; raise LEVEL or lower MIX. It needs no delay or modulation memory.

### Reverse

**REVERSE** (REVERB) is a reverse reverb, the dream-pop and shoegaze sound:
each note comes back as a wash that swells up and then stops dead, instead of
fading away. **TIME** is how long the swell lasts (100 to 650 ms). **SHAPE**
sets how it grows: at 100 it starts almost silent and rises steeply to the
end, a true reverse sound; at 0 it stays at one level and then cuts off (a
gated reverb). **MIX** is the balance between the guitar and the wash (100 =
wash only) and **TONE** how bright the wash is. Turning TIME while you play
bends the wash rather than clicking. It has no feedback, so it never rings on
past TIME. TIME follows tap tempo like a delay (footswitch, MIDI tap or MIDI Clock, the
website's tempo): it takes one TAP NOTE, and a beat too slow for 650 ms is halved
(at 60 BPM a quarter of 1,000 ms becomes an eighth, 500 ms), so the wash stays on the beat.
Saved presets keep their TIME until you tap. **QUALITY** STD (the default) is a little darker and costs about
60% of TAPE's DSP; HQ is denser and brighter and costs about 1.15 TAPE.
Switching QUALITY clears the wash (23 ms of dry guitar). It uses the delay
memory, so it cannot share a chain with a delay, SHIMMER or FREEZE. It starts
about 23 ms after you switch it on (it clears its memory first).

### Lo-fi tape reverb

**LOFI** (REVERB) is a dark, warm reverb that sounds as if it had been played
back from a worn cassette or VHS tape: its tail wobbles in pitch and melts
into soft tape saturation as it fades. **DECAY** is how long the tail rings
(from a short room to several seconds). **WEAR** is how worn the tape is: it
adds the slow wow and the faster flutter, pushes the tail harder into
saturation, and above 30 adds a little tape hiss that rides on the tail (it
stops with the tail, so the pedal stays silent when you are not playing).
**TONE** goes from a muffled cassette (0) to warm tape (100); the reverb never
gets bright, that is the point. **MIX** is the balance between the guitar and
the reverb (100 = reverb only) and **SIZE** how big the room is. With **TAIL**
ON the reverb rings out when you switch the slot off. With a STEREO output the
reverb is wide, and left plus right still adds up to the mono sound. It uses
the delay memory, so it cannot share a chain with a delay, SHIMMER, FREEZE or
REVERSE. **QUALITY** STD (the default) trims the tank for less DSP (about the
same as TAPE); HQ is the full tank (about 1.1 TAPE). They sound almost the
same, and switching keeps the tail ringing. It starts about 23 ms after you
switch it on (it clears its memory first).

### Verbity2

**VERBITY2** (REVERB) is a port of Chris Johnson's Airwindows Verbity2 (MIT): five
groups of feedback delays cross-coupled by Householder matrices, mixing the
input's repeats into a dense, coloured tail. **SIZE** sets the room size,
**DECAY** how long the tail rings, **TONE** how bright the tail stays (0 dark,
100 bright) and **MIX** the dry/wet balance (100 = reverb only). With **TAIL**
on, the tail rings out when you switch it off. **QUALITY** HQ (the default)
runs the tank at 24,000 Hz; STD runs a lighter tank (three of the five
groups) at 12,000 Hz with a darker top for about 35% of HQ's DSP (about 1.3
TAPE; HQ costs about 3.8 TAPE). Switching QUALITY clears the tail (23 ms of dry guitar). With a
STEREO output it spreads left and right while staying exactly mono when
summed. It uses the delay memory, so it cannot share a chain with a delay,
SHIMMER, FREEZE, REVERSE or LOFI. It starts about 23 ms after you switch it
on (it clears its memory first).

### Ducking reverb

**DUCKVERB** (REVERB) is a hall reverb that gets out of the way while you play
and blooms in the pauses, so a long tail never washes over the notes. It
listens to your playing: the louder you play, the lower the reverb goes, and
when you stop it swells back up on its own. **DECAY** is how long the hall
rings (0.4 to 12.8 seconds), **TONE** how bright the tail stays (0 dark,
100 bright), **DUCK** how far the reverb drops while you play (0 none, 100
about 22 dB down; it never goes fully silent) and **RELEASE** how slowly it
comes back after you stop (60 ms to 1.5 seconds). **MIX** is the balance
between the guitar and the reverb (100 = reverb only). With **TAIL** on, the
tail rings out when you switch the slot off. With a STEREO output the reverb
is wide, and left plus right still adds up to the mono sound. It uses the
delay memory, so it cannot share a chain with a delay, SHIMMER, FREEZE,
REVERSE, LOFI or VERBITY2 (about 1.1 TAPE of DSP). It starts about 12 ms
after you switch it on (it clears its memory first).

### ClearCoat

**CLEARCOAT** (REVERB) is a port of Chris Johnson's Airwindows ClearCoat (MIT):
a very dense, short studio room or ambience, sixteen feedback delays in four
groups cross-coupled by Householder matrices.
**SELECT** picks one of the original's 17 rooms by its seat count: 96 ROOM
(5 to 51 ms), the CLUBs (107 to 323 seats), THTR theatres (427 to 643) and
HALLs (809, 984 and 1541 seats, up to 203 ms of delays). **MIX** is the dry/wet
balance (0 dry, 100 reverb only). With **TAIL** on, the tail rings out when you
switch it off. **QUALITY** STD (the default) runs the room at 24,000 Hz for
about half the DSP (about 1.6 TAPE); HQ runs it at the full 48,000 Hz (about 3
TAPE). Changing SELECT or QUALITY fades the room out in about 1.5 ms and clears
it (23 ms of dry guitar), then the new room starts. With a STEREO output it
spreads left and right while staying exactly mono when summed. It uses the delay memory (so it cannot share a chain with a
delay, SHIMMER, FREEZE, REVERSE, LOFI or VERBITY2) and starts about 23 ms
after you switch it on.

### Tape saturator

**TAPESAT** (OVERDRIVE) is the sound of a tape recorder, not an echo:
it records with a treble boost, saturates, and plays back with the matching
treble cut, so quiet playing stays clear and loud highs soften instead of
clipping. **DRIVE** sets how hard the tape is pushed (the volume is
compensated), **BIAS** goes from a slightly warmer, asymmetric colour (0) to a
symmetric one (100), **TONE** sets the playback gap loss (higher is brighter,
60 is about 8 kHz), **MIX** blends the guitar with the tape (100 = tape only)
and **LEVEL** is the output (50 = unity). An 85 Hz playback head bump adds
warmth. It has its own small state, so it can sit in the same chain as a
delay or reverb; it does not use the delay memory and has no echo or flutter.

### Clear drive

**CLEARDRV** (OVERDRIVE) is a transparent overdrive: the clean guitar
is summed with a soft-clipped, gained copy of itself, so your clean part
never goes away and only the top is rolled off. **GAIN** sets how hard
the copy is pushed, **BASS** mixes the 180 Hz lows back in (lower is
tighter), **TREBLE** is the output low-pass (1.2 to 14 kHz) and **LEVEL**
is the output (50 = unity). **MODE** picks the clipper voice: CLEAR is
symmetric, ASYM biases it for even harmonics and RAY is a hotter,
brighter voice with more bass; the three modes are loudness-matched.
It has its own small state (no workspace), so it can sit in the same
chain as a delay or reverb.

**BASSDRV** (OVERDRIVE) is adapted from Airwindows BassDrive: a bass
overdrive that splits the signal into four bands, drives each on its own
and sums them into one last soft clip, a little like a SansAmp-style bass
preamp. **PRESENCE** drives the very top and comes in hard past about 80,
**HIGH**, **MID** and **LOW** drive their own bands (0 leaves a band out),
**DRIVE** pushes the sum into the last clip and **LEVEL** is the output
(50 = the original's level, 100 = +6 dB). It works on guitar too, as a
thick, mid-heavy drive. It has its own small state (no workspace).

**FREQOUT** (PITCH) is controlled amp feedback in the spirit of the
DigiTech FreqOut. Hold a note and, after **ONSET** (40 ms to 1.8 s), a
harmonic of it swells in and sings as long as the string rings. **TYPE**
picks the harmonic: **SUB** an octave down, **1ST** the note itself, **2ND**
an octave up, **3RD** an octave and a fifth, **5TH** two octaves and a
major third; **NAT LO** and **NAT HI** choose by the note (NAT HI climbs to
higher harmonics as the note sustains). **GAIN** is the harmonic's level and
drive (0 = off). **DRY OFF** mutes the guitar and leaves only the swell, like
an EBow. A new pick restarts the swell. Mono, no workspace.

### Fracture folder

**FRACTURE** (DISTORTION) is a wavefolder adapted from Airwindows
Fracture2. Past **THRESH** the wave folds back on itself instead of
being clipped, so turning up **DRIVE** adds new overtones that move as
you play, not just more compression. **FRACTURE** adds up to four extra
stages that fold harder and sound harsher, **TONE** is an output
low-pass (higher is brighter), **MIX** blends the clean guitar back in
and **LEVEL** is the output (50 = unity). It has its own small state (no
workspace), so it can sit in the same chain as a delay or reverb.

- Low DRIVE with FRACTURE OFF is a gritty, synth-like edge; DRIVE past 70
  with FRACTURE 3 or 4 is a sputtering, metallic fuzz.
- Single notes fold more clearly than chords.

### De-esser and air exciter

**DEESS** (DYNAMICS / EQ) tames harsh "S" sounds, on voice or a bright
guitar part. **FREQ** sets the ess band (4 to 10 kHz), **THRESH** how
loud that band has to get before it acts (100 is the most sensitive),
**DEPTH** how far it cuts, and **MODE** picks the cut: SPLIT cuts only
the band over half of FREQ, WIDE turns the whole signal down. The attack
is 1.5 ms and the release 35 ms. With DEPTH at 0 the sound is unchanged.

**EXCITER** (DYNAMICS / EQ) adds harmonics of the band over **TUNE** to
the dry signal, for air and presence at the top. **DRIVE** sets how hard
the harmonics are pushed, **MIX** blends the dry guitar against them
(0 dry, 100 harmonics only) and **MODE** picks the voice: AIR is the
soft one, CRISP brighter. Both effects have their own small state (they
share the voice module, no workspace), so they can sit in the same
chain as a delay or a reverb.

**POINT** (DYNAMICS / EQ) is a transient shaper adapted from Airwindows
Point: it brings the attack of the pick up or down without compressing.
**POINT** above 0 lets the attack jump out, below 0 holds it back and lifts
the tail, and 0 leaves the sound as it is. **SPEED** is how fast it reacts
(past about 40 it starts to follow the wave itself and adds grit; low
values make POINT reach further). **LEVEL** 50 is unity.

**GATELOPE** (DYNAMICS / EQ) is a gate adapted from Airwindows Gatelope that
closes by filtering instead of cutting: when you stop playing, the top
rolls off and the bottom thins out until nothing is left. **THRESH** is
where it opens (10 = -60 dB, 50 = -18 dB), **TREBLE** and **BASS** how long
the top and the bottom hold, **ATTACK** how softly it opens (0 fastest)
and **MIX** blends the dry guitar back in.

**POWERSAG** (DYNAMICS / EQ) is adapted from Airwindows PowerSag2: a power
supply running out of current, so loud playing sinks. **RANGE** sets how
long it remembers (low: a few milliseconds, the wave itself gets chewed;
high: a slow sag that starts from a lower level), **SAG** mixes it in
(100 full, 0 dry, -100 only what the sag took away) and **LEVEL** 50 is
unity. All three have their own small state (no workspace).

### Stereo and the ping-pong delay

The GP-5 has a stereo output. With **GLOBAL SETTINGS → AUDIO → OUTPUT MODE**
set to **STEREO**, the **PING** delay bounces its echoes between the left and
right outputs; **WIDTH** sets how far (0 = the same echoes on both sides).
Everything else in the chain stays mono, so stereo costs no extra DSP until a
stereo effect plays.

- With OUTPUT MODE **MONO**, PING is an ordinary delay with every echo at full
  level, so it sounds right through a single amp or speaker.
- Put PING near the end of the chain, after the amp and cab. Delays, reverbs
  and modulation may follow it and keep the stereo spread. If an amp, drive,
  cab, pitch or dynamics block comes after PING, it plays mono (the stereo
  echoes would skip that block otherwise); move PING after it to get stereo.
- PING's TIME is the time between echoes, up to 400 ms: each side repeats at
  twice that. (DIGI and TAPE go up to 800 ms; they share the same delay memory.)

### Dual Echo

**DUALECHO** (DELAY) is two separate echoes, A and B, each with its own TIME
and FBACK. With OUTPUT MODE **STEREO**, A comes out of the left only and B out
of the right only (as with PING, put no amp, drive, cab, pitch or dynamics
block after it, or it plays mono); in mono you hear both, each at half level.

- Try TIME A 375 ms and TIME B 500 ms (QUALITY STD) for a wide, rhythmic pair.
- **QUALITY** STD (the default) is darker and reaches 915 ms; HQ is brighter
  and stops at 457 ms (longer TIME settings play as 457 ms). Switching it
  empties both echoes.

### Auto panner

**AUTOPAN** (MODULATION) is adapted from Airwindows AutoPan: the guitar
swings between the speakers at **RATE**, which
[tap tempo](#tap-tempo-with-the-footswitch) also sets. **DEPTH** is how
far it swings. With **DRIFT** up, each swing comes a little faster or
slower than the last, so it never sounds mechanical; at 0 it keeps exact
time. **PHASE** 0 is a plain pan, 50 makes the sound circle around you
and 100 turns it into a tremolo.

**PITCHDLY** (DELAY) is adapted from Airwindows PitchDelay: an echo whose
repeats come back at another pitch, each repeat shifted again, so with REGEN
up they climb (or fall) in steps. PITCH 50 keeps the note, about 86 is an
octave up, about 24 an octave down, about 14 holds the repeats still and
below that they play backwards (a reverse echo). TIME runs from 35 ms to
743 ms. REGEN past about 70 makes the repeats grow and growl but they stay
bounded. FREQ and RESO set a band-pass in the repeats (RESO 0 is wide, 100 is
a narrow, vocal peak; FREQ swept by an expression pedal gives a filter-sweep
echo). MIX 50 is the full dry signal plus the full echo. It uses the delay
memory, so it takes the chain's one delay place.

**ANTDLY** (ANT DELAY, DELAY) is a short slapback echo, the single quick
repeat of a 1950s tape machine, light enough to share the delay memory with a
reverb: it lives in the free end that SHIMMER, FREEZE, REVERSE, LOFI, DUCKVERB
and PITCHDLY leave unused, so SHIMMER then ANT DELAY works in one chain.
**TIME** runs from 40 to 150 ms (110 by default), **LEVEL** is the echo's level
(the guitar always passes at full level), **REPEAT** 0 is one slap and higher
values add a few fading repeats, **TONE** goes from a dark, tape-like repeat to a
bright one. Only one ANT DELAY fits a chain, and it cannot share one with DIGI,
BBD, DELAY, TAPE, PING, DUAL ECHO, TAPE STOP, HAVOC, VERBITY2 or CLEARCOAT,
which need all the delay memory. It costs about half of TAPE's DSP.

- It needs OUTPUT MODE **STEREO**; in mono only the level moves (PHASE 100
  is the one setting that still sounds like a tremolo there).
- As with PING, an amp, drive, cab, pitch or dynamics block after it makes it mono.

### Nasty pitch, chorus ensemble and tape flutter

**NASTY** (PITCH) is adapted from Airwindows PitchNasty: a pitch shifter
that sounds like an old sampler, seams and all. **INTERVAL** moves the note
-12 to +12 semitones (7 is a fifth up, 12 an octave), **BEND** adds a smooth
+/-12 on top (100 = an octave up), so an expression pedal on BEND makes it a
whammy. **GRIND** is the length of the loop it reads: low values are smoother
but slightly late, high values buzz. **FEEDBACK** sends the shifted sound
back in, so it climbs (or falls) again with each pass. **MIX** 50 is half
guitar, half shifted; **LEVEL** 50 is unity. Single notes track best.

**ENSEMBLE** (MODULATION) is adapted from Airwindows ChorusEnsemble: four
chorus voices instead of one, at one, two, three and four times a base
delay, for a thick, string-machine chorus. **SPEED** 50 is about 0.9 Hz,
100 about 7 Hz; **DEPTH** spreads the voices; **MIX** 0 is dry, 100 only
the voices.

**FLUTTER** (MODULATION) is adapted from Airwindows Flutter2: the wobble of
a worn tape on its own, with no echo or reverb. **FLUTTER** is how far it
wobbles, **SPEED** the fastest it goes (each cycle picks a new, slower or
faster, rate at random, so it never sounds like a steady vibrato) and
**MIX** 100 is only the wobbled guitar.

All three use one of the modulation memories, so they can share a chain with
a delay or a reverb.

### Bass compressor

**BLEND** (DYNAMICS / EQ, BLEND COMP) has a third **PICKUP** setting for
bass: **BASS** gives a slower attack (about 20 ms, so the pluck comes
through) and a longer release (about 600 ms, so the low notes don't pump or
buzz), with no input pad; its detector also ignores the lows under about
100 Hz, so a low B doesn't duck the rest. SUSTAIN, BLEND and TONE work as on guitar; a
**BLEND** around 50 to 70 keeps the bass's own attack under the squeeze.

### Slicer

**SLICER** (MODULATION) cuts the guitar in a rhythm. PATTERN picks which
sixteenth notes of the bar sound and RATE is the tempo in beats a second:
2 HZ is 120 BPM. The easiest way to set it is
[tap tempo](#tap-tempo-with-the-footswitch) or MIDI clock.

- Put it after the amp and cab; held chords with distortion work best.
- With OUTPUT MODE **STEREO**, raise **WIDTH** to send each pulse to the other
  side. As with PING, an amp, drive, cab, pitch or dynamics block after it makes it mono.
- The tempo follows the clock, but the bar starts when the effect loads: it does
  not lock to the first beat of a song.

### Step filter

**STEPS** (MODULATION, STEP FILTER) moves a resonant filter in steps, in time
with the music. PATTERN picks the shape of the steps and RATE is the tempo in
beats a second (2 HZ is 120 BPM), so
[tap tempo](#tap-tempo-with-the-footswitch) and MIDI clock set it like SLICER.
Each step is a sixteenth note.

- **FREQ** is the cutoff of the lowest step (100 Hz to 4 kHz) and **DEPTH**
  how far the highest step reaches above it (up to 5 octaves). **RESO** makes
  the steps sing; **GLIDE** slides from one step to the next instead of jumping.
- **STEPS** is the length of the pattern: 16, 8 or 4 sixteenths. A rhythm
  pattern plays its first 8 or 4 steps; a contour (RAMP UP, RAMP DN, TRIANGLE,
  STAIRS) keeps its whole shape in the shorter cycle.
- **RANDOM** picks a new step at every sixteenth (sample and hold). **RND LOOP**
  draws a random pattern once and repeats it; choose another pattern and come
  back to draw a new one.
- **TYPE** LOWPASS is the classic synth sweep; BANDPASS is thinner and vocal,
  with about 4 dB of make-up so it stays as loud.
- It needs no delay or modulation memory. As with SLICER, the bar starts when
  the effect loads, not on the first beat of a song.

### Mono synth

**SYNTH** (PITCH, MONO SYNTH) turns single notes into a synth voice. It
follows the note you play and drives an oscillator through a resonant filter;
how hard you pick sets its volume and how far the filter opens.

- **WAVE** SQR follows the string itself, with no delay (the sound of the
  classic analog synth pedals). SAW and PULSE are smoother oscillators.
  SINE and TRI are soft, round tones, like a flute or a whistle.
- **OCTAVE** plays two or one octave down, the note itself, or an octave up.
- **CUTOFF** is the filter when you play softly, **RESO** makes it sing, and
  **ENV** is how far a hard pick opens it (up to 5 octaves). **DECAY** is how
  long a note rings after the pick (20 ms to 2 s).
- **GLIDE** slides from one note to the next (up to 300 ms).
- **MIX** 100 is only the synth; **LEVEL** 50 is unity.
- Play single notes, ideally on the neck pickup and before any drive: chords
  and heavy distortion confuse the tracking. It needs no delay or modulation
  memory.

### Pedal pitch

**WHAMMY** (PITCH, PEDAL PITCH) bends the pitch with a pedal. With the pedal
at the heel the guitar is untouched; at the toe it is shifted by **INTERVAL**:
an octave or a fifth down, a fourth, a fifth, an octave or two octaves up, or
**DIVE** (two octaves down, for dive bombs).

- With **EXP** ON, an expression pedal on MIDI CC 102 moves it, the same pedal
  as WAH (see [MIDI commands](MIDI%20Command.md#expression-pedal-and-wah)).
  Until a pedal moves, and with EXP OFF, the **PEDAL** knob sets the position:
  PEDAL 100 is a fixed shift.
- **MODE** DETUNE ignores INTERVAL and raises the guitar by up to 25 cents
  (PEDAL); with **MIX** around 50 it thickens the sound like a doubler.
- **MIX** 100 is only the shifted sound; **LEVEL** 50 is unity.
- Single notes track best; two octaves up and DIVE are grainier than the
  other intervals. It uses one of the three modulation memories, like DROP and
  OCTAVE.

### Harmonizer

**HARMNY** (PITCH, HARMONIZER) adds a second voice to the single notes you
play, and keeps it in the key of the song.

- **KEY** and **SCALE** are the song's key and scale: major, minor, dorian,
  mixolydian or major pentatonic.
- **VOICE** is the harmony note: a third, fifth or sixth above, an octave up,
  a third below or an octave down. In C major with 3RD UP, C plays with E, D
  with F and E with G, so the harmony moves between major and minor thirds as
  a real second guitar would. A note outside the scale takes the interval of
  the scale note below it.
- **TRACK** is how fast the harmony follows a new note: lower is smoother,
  higher is tighter.
- **MIX** 0 is the dry guitar, 50 guitar and harmony, 100 the harmony only;
  **LEVEL** 50 is unity.
- Play single notes: chords confuse the note tracking. It uses one of the
  three modulation memories.

### Granular delay

**GRAIN** (DELAY, GRANULAR DELAY) plays back small pieces, grains, of what
you played about **TIME** ago (20 to 918 ms; tap tempo sets it).

- **SIZE** is the length of a grain (20 to 200 ms) and **DENSITY** how many
  play at once (1 to 3).
- **PITCH** plays each grain at half speed (an octave down), as played, at
  double speed (an octave up), or picks one at random for each grain
  (RND OCT). **REVERSE** is how many of them play backwards.
- **SPRAY** scatters where the grains start; **FEEDBACK** records them back
  in so they pile up into a cloud.
- **QUALITY** ECO reaches 918 ms and costs about half; HQ is brighter but
  reaches 0.5 s (TIME stops at 480 ms). Changing it starts the grains again.
- It needs the delay memory, so it cannot share a chain with DELAY, TAPE,
  FREEZE or the other delay-memory blocks. The first grains come TIME after
  you start playing.

### Bass effects

**BASSAMP** (AMP / CAPTURE) is a bass DI preamp: **BLEND** mixes the clean
DI (0) with the preamp (100), **DRIVE** is how hard the preamp is pushed,
with an asymmetric soft drive that keeps the lows tight, **BASS**, **MID**
and **TREBLE** are the EQ (50 = flat) and **LEVEL** is the output (50 = unity).

**SUBOCT** (PITCH) adds one and two octaves below the note, the way the
analog pedals do it with a flip-flop divider: **DIRECT** is the clean bass,
**OCT 1** and **OCT 2** the two sub levels and **TONE** goes from a round
sub (0) to a square one (100). Single notes come out cleanest.

**BASSWAH** (MODULATION) is an envelope filter for funk and slap bass: a
resonant low-pass that opens with your attack. **SENS** is how far it opens,
**FREQ** where it rests (80 to 600 Hz), **RES** the peak (it never
self-oscillates), **DECAY** how long it takes to close again and **BLEND**
mixes the dry bass with the filter (100 = filter only).

**BASSEQ** (DYNAMICS / EQ, BASS GRAPHIC EQ) is a seven-band graphic EQ for
bass with the bands of the Boss GEB-7: **50** and **120** Hz for the low end,
**400**, **500** and **800** Hz for the mids, **4.5K** for the attack of
fingers and pick and **10K** for the top. Each band is ±15 dB (0 = flat) and
**LEVEL** is the output, ±15 dB, so it also works as a boost or a cut. The
three mids are narrower than the other bands, so they stay apart. It needs no
delay or modulation memory.

### Guitar pedals on bass (INSTR)

Many guitar models have a last setting, **INSTR**, with two values. **GTR**
(the default, and what every older preset loads) is the pedal as it always
was. **BASS** voices it for a 4- or 5-string bass: the low end below the
crossover goes around the effect clean, so the low B and E stay solid and in
tune, and only the mids and highs are driven, filtered or modulated.

- **Overdrives, distortions and fuzzes** (SCREAM, BLUESY, HORSE, BREAK,
  OBSESS, MOUSE, PLUS, FACE, BIG PI, YELLOW, MEGA, SAW, BLAST, CLIPPER,
  OCTAVIA, CLEARDRV): the drive works above about 160 to 200 Hz and the clean
  lows are mixed back under it at the effect's LEVEL. The fuzzes and high-gain
  models also soften the fizz above about 5 kHz.
- **Modulation** (PHASE, LADY, JET, VIBE, WARBLE, FOXY, ROTARY, CHORUS, WARM,
  ENSEMBLE, FLUTTER): the sweep works above about 100 to 150 Hz, so the low notes keep
  their level and pitch. PHASE and VIBE also sweep an octave lower, into the
  bass's range. WARBLE and FLUTTER keep the lows at the vibrato's centre delay,
  and ROTARY keeps the lowest notes out of the drum's swirl.
- **Compressors** (SQUASH, OPTO): the detector ignores the lows under about
  100 Hz and reacts more slowly, so a low note neither pumps the sound nor
  makes it buzz. BLEND has the same voicing on its PICKUP switch (BASS).
- **Wahs and filters** (WAH, ENVWAH, FILTRAMP): the sweep starts an octave or
  more lower (from about 80 to 100 Hz) and a quarter of the clean lows stays
  under the filter, so the note's fundamental is never lost.
- **CALIEQ**: the five sliders move to a bass amp's bands, 50, 125, 400,
  1000 and 4000 Hz (the sliders keep their printed names).

If you mostly play bass, set **GLOBAL SETTINGS → AUDIO → INSTRUMENT** to
**BASS**: every model above that you add to a block from then on starts with
INSTR at BASS, on the pedal and from the web editor. **GTR** is the default.
The setting only chooses where a newly added effect starts: effects already in
the chain and in your presets keep their own INSTR, and you can still change
INSTR on any effect. BLEND's PICKUP switch is not changed by this setting. In the
web editor, **All BASS** (in the edit tools) sets every INSTR of the preset on
screen to BASS in one step, for a preset that is saved for bass.

### Two amps with SPLIT

**SPLIT** (UTILITY / CAB) plays two chains side by side. The order of the blocks
decides which is which: everything before SPLIT is path A, and everything after
it is path B, which starts again from the clean guitar.

**US-DLX → IR → SPLIT → CHIME → IR**

On the pedal:

1. Select a block and press PARA two times. The list of effects opens.
2. For another category, tap the footswitch, turn PARA and press it. The amps
   are in AMP / CAPTURE; IR and SPLIT are in UTILITY / CAB.
3. Turn to the effect and press PARA. Check that **POWER** is ON.
4. Do the same for each block. Choose a cabinet in each IR block with **CAB**.
   Use **POSITION** to move a block.
5. Save the preset.

- **AMP A** and **AMP B** are the level of each path (100 = unity; both start at 50).
- **WIDTH** works with OUTPUT MODE **STEREO**: at 100, A is on the left and B on the right.
- SPLIT off plays path A alone. Both amps use DSP all the time.
- A drive before amp A is not heard in amp B: add another one after SPLIT.
- To share a cabinet, delay or reverb, join the two paths again (below).

#### Join the two paths again

The first **RAINSEL** after a SPLIT is its join: there path A and path B meet,
and every block after it plays on both, as one chain again.

**US-DLX → SPLIT → CHIME → RAINSEL → IR → DELAY → REVERB**

1. Put the RAINSEL right after the last block of path B. On the pedal it is
   **RAIN / JOIN** in UTILITY / CAB; in the website search, type *join*.
2. Chosen after a SPLIT, on the pedal or in the website, it starts with **DRY**
   and **WET** at 100, so both amps keep the levels set on SPLIT. The chain
   screen shows it as **A+B**, the website as **Join A+B**.
3. Add the shared blocks after it: one cabinet, the delay and the reverb for both amps.

- **DRY** is the level of path A and **WET** the level of path B (100 = as SPLIT
  leaves them).
- Leave the join ON. Switched OFF it plays path A alone, as SPLIT OFF does.
- One cabinet after the join saves a block and DSP against one cabinet on each path.
- WIDTH (STEREO) keeps A on the left and B on the right only when the blocks after
  the join are delays, reverbs or modulation; anything else plays both in the middle.
- A RAINSEL chosen before the SPLIT, or a second one after the join, is a plain
  RAINSEL (a blend with the clean guitar), with its own 50 / 50.
- A preset saved with a RAINSEL after a SPLIT already worked this way and sounds the same.

### Read the DSP meter

The DSP percentage on the Chain screen shows a **recent peak**, rather than
an average. It updates every 2.5 seconds. A preset change includes loading,
resetting effect histories and fading between sounds, so a brief switching
spike can remain on the meter for several seconds. Repeated preset changes
can keep that peak visible even when the settled presets run below 100%.

Above 100% means at least one measured audio block exceeded its processing
budget. Let the preset settle before judging its normal load. A brief high
reading alone does not mean the preset stays overloaded, but clicks or short
noise during the change are still switching issues worth reporting. If the
reading stays high while playing one preset, simplify the chain and report
the preset and effects used. Include whether the noise happens only during
switching or continues afterwards.

## 4. Amp heads and capture models

The algorithmic amp heads are Frost's own models, inspired by these familiar
amp styles (trademarks of their owners; see the notice in the [Effects list](Effects%20list.md)):

- US-DLX: Fender '65 Deluxe Reverb
- US-DBL: Fender Twin Reverb
- CHIME: Vox AC30 Top Boost
- JAZZ: Roland JC-120
- UK-800: Marshall JCM 800
- CALI: Mesa/Boogie Dual Rectifier
- BROWN: EVH 5150
- SL-100: Soldano SLO-100

CHIME's **CUT** progressively reduces treble over its full range. Higher CUT
means a darker sound; the midpoint retains the default voicing.

### SL-100 channels

SL-100 has three channels on its **MODE** control:

- **CLEAN:** one gain stage, open and glassy; stays clean at moderate GAIN.
- **CRUNCH:** two stages, mid-forward rock crunch.
- **LEAD:** three cascaded stages with a tight low end, for singing leads.
- **CLEAN BRT / CRUNCH BRT:** the same channels with the bright cap on, a
  treble lift that is strongest at low GAIN and fades as GAIN rises (as on
  the real amp; LEAD has none).

At the default settings LEAD and CRUNCH play about as loud as UK-800 and
CLEAN about 2 dB quieter, so switching channels in a preset needs little
LEVEL change. The power amp's low-end resonance is set per channel: more
thump on LEAD, less on CLEAN. Add an IR block after it, as with every head.

### Single coils and humbuckers

The factory presets and amp voicings are balanced for a medium-output guitar.
Single-coil pickups put out less signal, so high-gain amps (UK-800, CALI,
BROWN, SL-100 LEAD) and drives sound cleaner and thinner, and clean patches quieter.
Humbuckers put out more, so cleans break up sooner.

The high-gain heads cut deep bass before their gain stages and restore it
afterwards, like the amps that inspired them, so neck pickups stay tight on
power chords and triads. If a neck pickup still sounds woolly, lower BASS on
the amp rather than INPUT GAIN on every preset.

Match your guitar once with GLOBAL SETTINGS → AUDIO → **INPUT GAIN**, rather
than raising GAIN on every preset:

| Guitar | Try INPUT GAIN |
|---|---|
| Vintage-style single coils (Strat, Tele) | +3 dB; up to +6 dB for cleans and drives |
| Hot single coils, P-90s | 0 to +3 dB |
| Medium humbuckers | 0 dB |
| High-output or active humbuckers | -3 to -6 dB |

A quick check: on the Deluxe Clean preset, a hard strum should just begin to
break up.
INPUT GAIN affects every preset and is saved with your global settings.

These are **amp heads only**. Use a separate IR block for the cabinet when
listening through headphones, an audio interface or a full-range speaker.
With a physical guitar cabinet, choose whether to bypass the IR for your setup.

Drive/gain affects distortion; master and level affect the amp's response and
output balance. As a starting point for a newly added US-DLX or CHIME block,
MASTER 60 and LEVEL 57 are the current defaults. High-gain models may need
different levels. Match sounds by listening rather than copying knob values.

The **NAM** block plays NAM A2 captures natively: the pedal runs the A2 Lite part
of the original `.nam` file, not a conversion. **MODEL** chooses the capture (01–30 are
yours; 00 is none), **GAIN** the level into it, **LEVEL** the output and **BASS**,
**MIDDLE** and **TREBLE** the tone after it. Add an **IR** block for the cabinet, or leave
it out for a capture that includes one. A chain takes one NAM and one IR block, and the
pedal keeps the IR block right after the NAM: together they add no more delay than one
of them. Next to the two there is room for seven effects. A preset from regular 44.1 kHz
Frost opens with its NAM block off and without a capture.

Frost contains no capture: add your own as described below. Until then the NAM block passes
the guitar through, still with GAIN, LEVEL and the tone, and an IR block after it keeps working.

A NAM saved with a cab of its own by an earlier 48 kHz test build opens with an IR block
set to the built-in cab. When all nine blocks are in use, the built-in cab stays in the NAM block, with its
**CAB**, **CAB VOL**, **LOW CUT** and **HIGH CUT**; replace another effect with an IR
block to move it there.

### Wah with an expression pedal

**WAH** (MODULATION) is a foot-controlled wah in the style of the classic
inductor wah pedals. **PEDAL** sets its position from heel (0, about 350 Hz)
to toe (100, about 2.2 kHz), **Q** its resonance (50 is the classic setting),
**LEVEL** the output (50 = unity). With **EXP ON** an expression pedal on MIDI
CC 101 moves it, for example one plugged into an M-VAVE Chocolate Plus; see
[MIDI commands](MIDI%20Command.md#expression-pedal-and-wah). With EXP OFF,
or before the pedal has moved, PEDAL holds it in place. While no WAH is
switched on, the same pedal is an input volume pedal.

### Add a capture model

1. Open **NAMs & IRs → NAM captures** on the website.
2. Choose a NAM A2 `.nam` file that includes the Lite part.
3. Choose a name and one of the 55 positions, then write it to the pedal and confirm.
4. Select it in the NAM block's **MODEL** list, on the website or the pedal, and
   save the preset.

Replacing a position changes all presets that use it. A NAM set to an empty
position passes the guitar through. Cabinets have their own list: see
[Cabinet IRs](#5-cabinet-irs).

## 5. Cabinet IRs

An IR adds the frequency response of a captured cabinet/microphone setup. It
does not replace an amp head. Place IR after the amp for a typical direct tone.

- **CAB 00:** the built-in cabinet. Release firmware uses "Cookie Monster"
  from the Jesters Brutal Pack (CC0, credited in THIRD_PARTY_NOTICES.md);
  custom source builds may use a different cabinet or the synthetic diagnostic FIR.
- **CAB 01–42:** custom cabinets written from the website (nine-slot firmware;
  the six-slot versions had 01–63).
- **VOL 80:** default for a newly added IR block; adjust by ear for your chain.
- **LOW CUT:** removes low end below the set frequency (12 dB/octave),
  10–400 Hz. **0 HZ** is off (the default).
- **HIGH CUT:** removes treble above the set frequency (12 dB/octave),
  1,000–19,750 Hz. **20000 HZ** is off (the default).

Presets saved before these controls existed load with both cuts off and sound
unchanged. LOW CUT and HIGH CUT act on the cabinet sound before VOL and the
bypass fade.

Cutoff changes glide to their new settings. Returning HIGH CUT to **20000 HZ**
turns that filter off when the glide settles; the lowest active LOW CUT and
HIGH CUT settings remain reachable after editing from an off setting.

### Add and select a cabinet

1. Open **NAMs & IRs → Cabinet IRs → Add cabinet** and choose a cabinet
   `.wav` file.
2. Choose a name and CAB number, then **Write to pedal** and confirm.
3. Choose **Use in this block** when offered, or open the IR block in the
   Editor and select its name in **CAB**. On the pedal, select its CAB number.
   Uploading a file alone does not select it in the active chain.
4. Save the preset on the website or pedal to retain the CAB selection and IR settings.

The cabinet list also offers **Rename**: edit its prefilled name and choose
**Save** or **Cancel**. This preserves its CAB number, audio data and preset
references. **Add a cabinet…** in the Editor's CAB dropdown opens the import
form directly. Names are limited to 15 characters.

The website converts supported WAV files to a mono, 44.1 kHz, 512-tap response, which the pedal plays at 48 kHz.
Long reverberation tails are not retained as a full room impulse response.
Replacing a CAB number changes every preset referencing it. If a referenced
custom cabinet is missing, Frost uses the built-in cabinet until it is replaced.

The cabinet runs on the pedal's second processor, straight from its file: a preset
with another cabinet or capture is ready after a short silent fade. Preset changes
cut effect tails; this is not gapless switching.

If IR seems bypassed, check that the block is enabled and Global **CAB OVERRIDE**
is OFF. If the tone is quiet, check amp level, IR VOL, Global OUTPUT LEVEL and
the physical volume control before adding more gain everywhere.

## 6. Save and manage presets

Frost has **60 editable preset slots**. On first use with empty Frost preset
storage, slots 01–20 receive factory sounds and 21–60 remain empty. Factory
sounds use ordinary slots: rename, overwrite or delete them to use all 60 for
your own sounds. Updating firmware preserves an existing Frost bank.

### Coming from an earlier Frost

Presets of regular nine-slot Frost load as they are, with a NAM block off (see
[section 4](#4-amp-heads-and-capture-models)); longer times than the ones
this version reaches play at its maximum. Six-slot presets (0.1) and the first nine-slot
ones have to be converted by regular Frost 0.2 first: until then the pedal shows them as
empty and refuses to save, so nothing is lost. Presets saved by this version look empty on regular Frost.
**Back up everything first** (section 9).

### Save the current sound

1. Finish editing on the pedal or website.
2. On the pedal, open the preset list: on the chain, turn PARA to the title
   bar (the preset name) and press PARA, or press PARA on the preset card
   (LIST: PRESETS). The list opens on the preset you are playing.
3. To keep the preset's number and name, turn PARA one step back to the top
   row, **SAVE PRESET**, and press PARA. It saves at once.
4. To save under another number, choose that number, press PARA, select
   **SAVE** and press PARA again. Saving to an occupied number replaces it.

SAVE PRESET is greyed out until a preset has been loaded or saved. To load
through this list, choose the preset number, press PARA, select **LOAD** and
press again. **BACK**, at the end of the list, closes it. The preset card
offers quicker footswitch navigation: a tap goes to the next of the 60 slots.
An empty slot shows **EMPTY** and loads an empty chain, so your guitar passes
through unchanged; build a sound there and SAVE PRESET keeps it in that slot.

The website's **Presets** page can rename, reorder, duplicate, export and
delete stored presets. To store Editor changes from the website, choose
**Save to slot NN** (the current preset, same name) or **Save as…** (another
number or name). Confirm the destination; an occupied number is replaced. The
on-pedal SAVE workflow remains available.

The pedal remembers the preset you are on and starts with it after a power
cycle. It stores your choice once you have stayed on a preset for about two
seconds and stopped playing for a moment, because saving briefly interrupts
the cabinet IR. Quickly browsing through presets stores only the one you stop
on. An empty slot is not remembered: the pedal then starts with the last
stored preset you used. A preset from regular Frost that used FCM is not
started with either: the pedal then starts with NAM and IR. Unsaved edits are not kept: SAVE the preset to keep them.

### Factory sounds

| Slot | Preset | Slot | Preset |
|---|---|---|---|
| 01 | Acoustic | 11 | Classic Crunch |
| 02 | Deluxe Clean | 12 | Arena Rock |
| 03 | Twin Sparkle | 13 | Brown Crunch |
| 04 | Jazz Club | 14 | Modern Rhythm |
| 05 | Nashville Snap | 15 | Tight Metal |
| 06 | Brit Jangle | 16 | Singing Lead |
| 07 | Edge of Chime | 17 | Fuzz Sunset |
| 08 | Blues Breakup | 18 | Liquid Vibe |
| 09 | Texas Drive | 19 | Funk Filter |
| 10 | Vintage Trem | 20 | Ambient Bloom |

Acoustic uses compression, acoustic simulation and reverb, without an amp head
or electric cabinet. Factory reverb mix/effect level stays at or below 25%.
Factory amp master and output levels are set individually for each sound;
your guitar and playing can still produce differences. Vintage Trem starts
with Classic Tremolo at 2.10 Hz. Updated factory settings apply when an empty
bank is initialized; firmware updates preserve your existing saved presets.

## 7. Songs and setlists

A song contains named parts such as Intro, Verse and Chorus. Each part refers
to an existing preset number. A setlist arranges songs in performance order.

1. Save the presets you want to use first.
2. Open **Setlists** on the website. If preserving an existing pedal
   setlist, use **Read from pedal** before editing your draft.
3. Create a song, name its parts, and assign a preset number to each part.
4. **Add the song to the setlist order.** A song in the library alone will not
   appear in the pedal's performance setlist.
5. Name the setlist, arrange the songs, and choose **Save setlist to pedal**. Confirm
   and wait for the transfer and display refresh to finish.
6. On the pedal, choose GLOBAL SETTINGS → DISPLAY → **LIST → SETLIST**, then
   **BACK** two times. The song card is the LIST screen: turn PARA back from
   block 1.

The song card shows the song name in a band and the current part below it
(refer to [Pedal Screens](Pedal%20Screens.md#songs)). Tap the footswitch to advance a part. From a song's last part, the next tap
loads the next song's first part. It stops at the end of the setlist.

A footswitch hold goes to the previous part when FOOTSWITCH → **HOLD** is **BACK**
(on the song card and on the chain); with **TUNER** (default) it opens the tuner.
Previous part crosses song boundaries and stops at the beginning. Press PARA
for the next song; turn PARA to go back to the chain. With LIST set to SETLIST,
the pedal starts on the song card at the first part of the first song.

There is one active setlist on the pedal. Use JSON export/import on the website
to keep alternatives on your computer. Browser drafts are separate from pedal
storage and are not transferred until you save.

The limits are up to 64 library songs, 16 parts per song and 64 performance
entries, subject to shared storage. For example, 44 songs with four parts or
32 songs with six parts fit. The website checks the storage limit.

Parts reference slot numbers, not copies of presets. Moving, deleting or
replacing a preset changes what referencing parts play. Check your setlist
after reorganizing presets. Preset changes reset effect histories; delay and
reverb tails do not spill over. Avoid editing/writing storage while performing,
as saving can briefly interrupt audio.

## 8. Global settings and tuner

Hold PARA on a home screen to open **GLOBAL SETTINGS**. It lists four
menus: **AUDIO**, **DISPLAY**, **TAP TEMPO** and **SYSTEM**. Turn to select a row and press to
open a menu or edit a setting; turn to change the value and press again.
**BACK** (or the footswitch) goes up one level; BACK in GLOBAL SETTINGS saves
and exits.

<table><tr>
<td align="center"><img src="../assets/docs/screen-settings.png" alt="GLOBAL SETTINGS: AUDIO, DISPLAY, FOOTSWITCH (turn on for TAP TEMPO and SYSTEM)" width="330"><br><sub>GLOBAL SETTINGS: AUDIO, DISPLAY, FOOTSWITCH; turn on for TAP TEMPO and SYSTEM</sub></td>
<td align="center"><img src="../assets/docs/screen-settings-tap-tempo.png" alt="TAP TEMPO: on/off, note and target; turn on for TEMPO LED" width="330"><br><sub>TAP TEMPO: on/off, note and target; turn on for TEMPO LED</sub></td>
</tr></table>

| Menu | On screen | Values (default first or marked) | Purpose |
|---|---|---|---|
| AUDIO | **INPUT** (input gain) | -20 to +20 dB, default +0 dB | Input level; match your pickups (single coils about +3 to +6 dB, see section 4) |
| AUDIO | **OUTPUT** (output level) | 0–100%, default 100% | Scale overall output |
| AUDIO | **MODE** (output mode) | MONO (default), STEREO, BALANCED | MONO sends the same signal to both outputs. STEREO lets stereo effects (PING) spread across the left and right outputs; everything else stays mono. BALANCED is a mono balanced line: the left output carries the signal and the right output the same signal inverted, for a TRS cable into a balanced input (tip minus ring then gives twice the signal) — not for a stereo amp setup |
| AUDIO | **CAB OVR** (cab override) | OFF (default), ON | ON bypasses IR blocks globally without changing presets |
| AUDIO → GLOBAL EQ | **BASS**, **MIDDLE**, **TREBLE** | -12 to +12 dB, default +0 dB | Three-band output EQ; 0 dB is flat |
| AUDIO | **MONITOR** (direct monitoring) | ON (default), OFF | ON (default) mixes the chain with USB playback; OFF hears USB playback alone. Recording is unchanged; without USB playback, direct sound remains audible |
| AUDIO | **REC** (USB recording) | STEREO (default), WET+DRY | What the computer records. STEREO: the pedal's output (in BALANCED, the mono signal on both channels). WET+DRY: left the effects in mono, right the dry guitar before INPUT and the effects |
| AUDIO | **INSTR** (instrument) | GTR (default), BASS | The INSTR a newly added guitar model starts with; effects already in the chain or in presets keep theirs (section "Guitar pedals on bass") |
| DISPLAY | **HOME** | CHAIN (default), STOMP | The home screen |
| DISPLAY | **LIST** | PRESETS (default), SETLIST | What the LIST screen before block 1 shows: the preset card or the song card. With SETLIST the pedal starts on the song card |
| DISPLAY | **CHAIN** (signal chain size) | SMALL, MEDIUM (default), LARGE | Size of the CHAIN home screen. SMALL: every block in a 3×3 grid. MEDIUM (default): the 2×3 grid; with more than six blocks, turning PARA past the last block shows the next page (dots at the bottom right). LARGE: the selected block large in the centre with its category, its neighbours either side and a dot per block below. PARA and the footswitch work the same in all three |
| DISPLAY | **BRIGHT** | 0–100% in steps of 10, default 100% | Screen brightness |
| FOOTSWITCH | **FOOTSW** | BLOCK (selected block, default), CTL, A/B | Shown while HOME is CHAIN. BLOCK: the footswitch switches the selected block. CTL: a tap toggles the current preset’s CTL-enabled effects on the chain (Stomp always switches the selected block). A/B: a tap swaps the current preset and the one before it |
| FOOTSWITCH | **HOLD** | TUNER (default), BACK | What a footswitch hold does on every home screen (chain, Stomp, LIST screen). TUNER: open the tuner. BACK: the previous preset, or the previous song part when LIST is SETLIST; the screen stays |
| FOOTSWITCH | **LED ON** | EFFECT (default), MINT, GREEN, BLUE, ICE, PURPLE, PINK, RED, ORANGE, YELLOW, WHITE | Footswitch light while the selected effect is on. EFFECT uses the colour of the selected effect's category. The footswitch shows the colour while you choose it |
| FOOTSWITCH | **LED OFF** | DARK (default), RED, BLUE, WHITE, EFFECT (all dim) | Footswitch light while the selected effect is off. Both can also be chosen on the website's Controller page |
| TAP TEMPO | **TAP TEMPO** | OFF (default), ON | OFF: usual footswitch. ON: on a delay or modulation effect, taps set the tempo and a hold switches it on/off; the light flashes on the beat |
| TAP TEMPO | **NOTE** (tap note) | 1/4 (default), 1/8 DOT, 1/8 | The note a tap sets. Also applies to MIDI tap and MIDI Clock |
| TAP TEMPO | **TARGET** (tap target) | BLOCK (default), ALL | BLOCK: a footswitch tap sets the selected effect. ALL: it sets every tempo effect in the chain (GLOBAL TAP) |
| TAP TEMPO | **TEMPO LED** (tempo light) | ON (default), OFF | With TAP TEMPO ON: ON flashes the footswitch light yellow on the beat of a tempo effect |
| SYSTEM | **FW** | FROST | Read-only |
| SYSTEM | **VER** | the installed version | Read-only |
| SYSTEM | **BLUETOOTH** | ON (default), OFF | ON enables BLE MIDI; OFF stops advertising and disconnects clients. Saved globally |
| SYSTEM | **RESET** (reset settings) | asks first | Reset global preferences while retaining stored sounds and songs |
| SYSTEM | **FACTORY** (factory reset) | asks first | Erase user presets, models, cabinets, songs and settings after confirmation |

Global EQ follows the complete effect chain, consumes no effect slot and stays
the same when switching presets. It also remains active during MIDI global
bypass, as an output correction. Flat global EQ skips its audio processing.
Leave GLOBAL SETTINGS with BACK to save it with the other settings.

To use the tuner, set FOOTSWITCH → HOLD to TUNER (the default) and hold the
footswitch on a home screen. Holding never switches the selected block: bypass
happens only when a short tap is released. Tap the
footswitch to exit. In the tuner, press PARA to unlock reference adjustment,
turn to choose 425–450 Hz, and press to lock again; the usual reference is 440 Hz.
The output is silent while you tune. When you close the tuner, the effects start
again from silence (delay and reverb tails do not come back) and the sound fades
in over about a third of a second. On FREEZE or a momentary effect with FOOT set
to LATCH or MOMENT, the footswitch plays the effect instead: select another
block to open the tuner.

### MIDI performance control

USB MIDI controllers can recall presets, switch blocks, control parameters
and expression, tap tempo, open the tuner, change scene masks, bypass globally
and supply MIDI Clock. Blocks 7–9 have their own CC numbers (block on/off
CC 7–9, a second scene CC 107). Use channel 1 and the mappings in
[MIDI commands](MIDI%20Command.md). A Chocolate Plus uses its USB host port;
controllers without a host need a computer or compatible MIDI host/router.
These new functions require physical testing with your controller setup.

The website's **Presets → Load** button also recalls a saved sound without
touching the pedal. Save current live edits first if you want to keep them.

## 9. Backups

Connect the pedal, open **Presets**, and choose **Back up everything**. Keep the
downloaded `.frostbackup` file. Current backups include stored presets, models,
IRs, global settings and songs/setlist; they do not include unsaved live edits.

**Restore backup** replaces pedal data with the backup's contents after
confirmation. Back up the current contents first. Restart after restoring
global preferences. A Frost backup is separate from Valeton stock data and is
not a firmware image.

## 10. Troubleshooting and preview feedback

| Symptom | Check |
|---|---|
| Cannot connect | Desktop Chrome/Edge, USB data cable, MIDI permission, other editors/tabs closed; reconnect and reload |
| Old page or unexpected website error | Hard reload with Ctrl+Shift+R |
| Edits disappear | Save the chain with on-pedal PRESETS → destination → SAVE |
| Uploaded IR has no effect | Select its CAB number, enable IR, and turn CAB OVERRIDE OFF |
| NO SETLIST | Add library songs to performance order and Save setlist to pedal |
| Part will not load | Check that its referenced preset exists |
| Quiet or distorted sound | Check input/output gain, amp/IR levels, physical volume and downstream input level |
| High-gain amps sound thin with single coils, or cleans break up with humbuckers | Match your pickups with INPUT GAIN (section 4, "Single coils and humbuckers") |
| Overload or repeated cuts | Select a lighter preset; report the exact chain and reproduction steps |
| Sound drops out briefly, then fades back in | The audio processor caught an invalid signal, reset the effects and resumed after about 50 ms. If it happens three times within two seconds, the output stays silent until you restart the pedal. Report the chain and steps |
| CHAIN TOO BIG | The chosen effects do not fit together; replace one of the larger effects (see section 3) |
| DSP LIMIT | The chain would overload the audio processor; replace a heavy effect (see section 3) |
| MEMORY IN USE | The new block needs a memory another block holds (SHARES WITH names it): two delays, two reverbs of the REVERB/SPACE/SPRING kind, or a pair the delay memory cannot hold (see A delay beside a reverb that uses the delay memory) |
| The computer sees no GP-5 audio device | The release includes USB audio. Check the installed version, USB data cable and computer audio-device settings |
| A phone cannot find the GP-5 over Bluetooth | Set SYSTEM → BLUETOOTH to ON and connect through a BLE MIDI client to Frost; ordinary Bluetooth audio pairing is not supported |
| The phone or computer lists the pedal as **OpenGP5** | Earlier images gave that name after connecting and the device kept it. Remove (forget) the pedal in its Bluetooth settings or MIDI app and connect again: it shows as **Frost** |

This is the initial preview firmware. Not every hardware setup and heavy chain has been
qualified. Report firmware version, OS/browser, guitar/pickups, audio
routing, preset/chain/CAB, exact steps and whether a reboot changes the problem.
Include a recording or backup when useful, and send it directly to the person
who supplied your preview firmware.

## 11. Effects

All effects and amps, their controls and the pedals that inspired them are in
the [Effects list](Effects%20list.md).

## 12. A simple first session

1. Load Deluxe Clean at low listening volume.
2. Choose Chain view, turn PARA to IR, and tap the footswitch to compare
   cabinet on/off. Only that selected block is toggled.
3. Press PARA on an effect, adjust one value and use BACK to return.
4. Save to an unused preset using PRESETS → destination → SAVE.
5. Turn PARA back from block 1 to the preset card and tap the footswitch to
   step through saved sounds.
6. Hold the footswitch to tune (FOOTSWITCH → HOLD = TUNER), then tap it to return.
7. Back up the saved bank from the website before making larger changes.

More detail: [Website Guide](Website%20Guide.md) ·
[Installation Guide](Installation%20Guide.MD).
