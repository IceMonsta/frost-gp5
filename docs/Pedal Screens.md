<p align="center"><img src="../assets/branding/frost_logo.webp" alt="GP-5 Frost" width="340"></p>

# Frost for Valeton GP-5: Pedal Screens

This guide shows the screens of the Frost firmware on the GP-5. It tells you how to use each screen with the pedal
controls. For the other functions, refer to the [User Guide](User%20Guide.md).

The pictures in this guide come from the firmware code. To make them again, refer to
[Make the pictures again](#11-make-the-pictures-again).

## Contents

1. [Pedal controls](#1-pedal-controls)
2. [Home screen: the signal chain](#2-home-screen-the-signal-chain)
3. [The LIST screen: presets or songs](#3-the-list-screen-presets-or-songs)
4. [Home screen: STOMP](#4-home-screen-stomp)
5. [The block menu](#5-the-block-menu)
6. [Change the effect of a block](#6-change-the-effect-of-a-block)
7. [CTL mode](#7-ctl-mode)
8. [Global settings](#8-global-settings)
9. [Tuner](#9-tuner)
10. [Screen colours](#10-screen-colours)
11. [Make the pictures again](#11-make-the-pictures-again)

## 1. Pedal controls

The pedal has two controls: the **PARA** knob and the **footswitch**.

| Control | Action |
|---|---|
| Turn PARA | Select a block, a menu row or a value. |
| Push PARA | Open the selected item. In a value edit, push again to stop the edit. |
| Push and hold PARA (on a home screen) | Open GLOBAL SETTINGS. |
| Push the footswitch (on a home screen) | Switch the selected block on or off. On the LIST screen, go to the next preset or song part. |
| Push the footswitch (in a menu) | Go back one level. This cancels a choice that you did not confirm. |
| Push and hold the footswitch (on a home screen) | Open the tuner, or go back one preset or song part. GLOBAL SETTINGS → FOOTSWITCH → **HOLD** sets this (**TUNER** or **BACK**). |

A block switches when you lift your foot.

## 2. Home screen: the signal chain

The home screen shows the signal chain. The chain has nine blocks. The signal goes from the input to the first
block, then through each block in sequence.

- A **filled** block is on.
- An **outlined** block is off (bypassed).
- A **blue frame** shows the selected block.
- The tag on a block tells you its function. For example, **OD** is an overdrive and **DLY** is a delay.

Turn PARA to select a block. Push PARA to open the block menu (refer to [section 5](#5-the-block-menu)).

The chain has three sizes. **MEDIUM** is the default.

<table><tr>
<td align="center"><img src="../assets/docs/screen-chain-small.png" alt="SIGNAL CHAIN SMALL" width="330"><br><sub>SMALL: all nine blocks</sub></td>
<td align="center"><img src="../assets/docs/screen-chain-medium.png" alt="SIGNAL CHAIN MEDIUM" width="330"><br><sub>MEDIUM: six blocks on each page</sub></td>
</tr><tr>
<td align="center"><img src="../assets/docs/screen-chain-large.png" alt="SIGNAL CHAIN LARGE" width="330"><br><sub>LARGE: three blocks, each tag as tall as the block</sub></td>
<td></td>
</tr></table>

To change the size of the chain:

1. Push and hold PARA. GLOBAL SETTINGS opens.
2. Select **DISPLAY** and push PARA.
3. Select **CHAIN** and push PARA.
4. Turn PARA to select **SMALL**, **MEDIUM** or **LARGE**.
5. Push PARA.
6. Select **BACK** two times to save and go back to the home screen.

## 3. The LIST screen: presets or songs

The LIST screen is before block 1 of the chain. To open it, turn PARA back from block 1. You can also turn PARA
forward from the last block. To go back to the chain, turn PARA forward.

The LIST screen shows presets or songs. You select one of the two in GLOBAL SETTINGS → DISPLAY → **LIST**. The same
LIST screen is used from the CHAIN and the STOMP home screens.

### Presets

<p align="center"><img src="../assets/docs/screen-list-preset.png" alt="LIST screen with presets" width="330"><br><sub>The preset card</sub></p>

The preset card shows:

- The preset number at the top left. A star (**\***) shows that you changed the sound after you loaded the preset.
- The DSP load at the top right.
- The preset name, as large as possible.

The card is always light (the paper colour of the Flat Lite skin), with black text.

| Control | Action |
|---|---|
| Push the footswitch | Go to the next preset slot. After slot 60 comes slot 01. An empty slot shows **EMPTY** and loads an empty chain. |
| Push and hold the footswitch | Open the tuner, or load the previous preset. GLOBAL SETTINGS → FOOTSWITCH → **HOLD** sets this (**TUNER** or **BACK**). |
| Push PARA | Open the preset list. |
| Turn PARA | Go back to the blocks of the chain. |

<p align="center"><img src="../assets/docs/screen-preset-list.png" alt="The preset list" width="330"><br><sub>The preset list</sub></p>

In the preset list, select a preset and push PARA. Then select **LOAD** or **SAVE** and push PARA. **SAVE PRESET**,
at the top of the list, saves the current sound in the current preset. **BACK**, at the end of the list, closes it.

### Songs

<table><tr>
<td align="center"><img src="../assets/docs/screen-list-song.png" alt="LIST screen with a song" width="330"><br><sub>The song card: song NIGHT RIDE, part INTRO</sub></td>
<td align="center"><img src="../assets/docs/screen-list-song-part-2.png" alt="The next part of the song" width="330"><br><sub>Push the footswitch: the next part (SOLO)</sub></td>
</tr><tr>
<td align="center"><img src="../assets/docs/screen-list-song-next.png" alt="The next song" width="330"><br><sub>Push PARA: the next song (SLOW BURN, VERSE)</sub></td>
<td></td>
</tr></table>

The song card shows the song name in a band at the top and the current part below it. Both are as large as
possible.

The colours tell you where you are:

- The **band** changes colour for each song in the setlist. Two songs that follow each other always have different
  colours.
- The **part** has a colour for each type of part: INTRO blue, VERSE green, CHORUS red, SOLO yellow, BRIDGE purple and
  OUTRO grey. A part name that starts with one of these words (for example **VERSE 2**) has the same colour. Other
  part names get a colour from their position in the song.
- If the preset of a part is missing, the part area is red and shows **PRESET MISSING**.

| Control | Action |
|---|---|
| Push the footswitch | Go to the next part. After the last part of a song, the next song starts. |
| Push and hold the footswitch | Open the tuner, or go to the previous part. GLOBAL SETTINGS → FOOTSWITCH → **HOLD** sets this (**TUNER** or **BACK**). |
| Push PARA | Go to the next song. |
| Turn PARA | Go back to the blocks of the chain. |

You make the songs and the setlist on the website. You cannot make them on the pedal. Refer to
[Songs and setlists](User%20Guide.md#7-songs-and-setlists) in the User Guide.

### Select presets or songs

1. Push and hold PARA. GLOBAL SETTINGS opens.
2. Select **DISPLAY** and push PARA.
3. Select **LIST** and push PARA.
4. Turn PARA to select **PRESETS** or **SETLIST**.
5. Push PARA.
6. Select **BACK** two times to save and go back.

With **SETLIST**, the pedal starts on the song card. With **PRESETS**, the pedal starts on the home screen (CHAIN or STOMP).

## 4. Home screen: STOMP

<p align="center"><img src="../assets/docs/screen-stomp.png" alt="STOMP" width="330"><br><sub>STOMP: the selected block, large</sub></p>

STOMP shows one block at a time, large. You can read it from a distance. The top line shows the position of the
block (for example **2/9**). When the block is on, the full screen shows the color of the block. When the block is
off, the screen is dark and the color of the block is a frame at the edge.

- Turn PARA to select a block.
- Push the footswitch to switch the selected block on or off. In STOMP, the footswitch always switches the selected
  block. The CTL mode has no effect in STOMP.
- Push PARA to open the block menu.

To use STOMP as the home screen, set GLOBAL SETTINGS → DISPLAY → **HOME** to **STOMP**.

## 5. The block menu

Push PARA on a block to open its menu. The menu shows three controls on each page. Turn PARA to move from one
control to the next. The page moves when you go past the last control.

### The effect

<table><tr>
<td align="center"><img src="../assets/docs/screen-block-effect.png" alt="The block menu opens on the effect" width="330"><br><sub>The menu opens on the effect (blue frame)</sub></td>
<td align="center"><img src="../assets/docs/screen-block-knob.png" alt="One turn: the first knob" width="330"><br><sub>Turn PARA one step: the first knob</sub></td>
</tr></table>

The menu opens on the effect. The effect name uses two thirds of the first page. Push PARA here to select a different
effect (refer to [section 6](#6-change-the-effect-of-a-block)).

### Knobs and switches

Each parameter shows its name at the top, a knob or a switch, and its value at the bottom.

1. Turn PARA to select the parameter.
2. Push PARA. The value changes to blue.
3. Turn PARA to change the value. You hear the change immediately. Turn slowly to change the value by one step. Turn
   quickly to change the value by ten steps (for example, 0 to 100 in approximately ten clicks).
4. Push PARA to stop the edit.

<table><tr>
<td align="center"><img src="../assets/docs/screen-block-value.png" alt="A value edit" width="330"><br><sub>A value edit: the value is blue</sub></td>
<td align="center"><img src="../assets/docs/screen-block-rotary.png" alt="A rotary selector" width="330"><br><sub>A parameter with more than two words: a rotary selector</sub></td>
</tr></table>

A parameter with two words (for example **ON** and **OFF**) is a slide switch. A parameter with more words is a rotary
selector. Save the preset to keep your changes.

### Other controls

After the parameters, the menu has these controls:

| Control | Use |
|---|---|
| **CAB** | Only on an IR block. Push PARA to open the list of cabinet IRs. |
| **POSITION** | Push PARA. Turn PARA to select a new position in the chain. Push PARA to move the block. |
| **REMOVE** | Push PARA. The word **SURE** shows in red. Push PARA again to remove the effect from the block. To cancel, turn PARA or push the footswitch. |
| **CTL** | Push PARA. Turn PARA to select **ON** or **OFF**. Push PARA. Refer to [section 7](#7-ctl-mode). |
| **POWER** | Push PARA to switch the block on or off. |
| **BACK** | Push PARA to go back to the home screen. |

<table><tr>
<td align="center"><img src="../assets/docs/screen-block-position.png" alt="POSITION" width="330"><br><sub>POSITION: the place of the block in the chain</sub></td>
<td align="center"><img src="../assets/docs/screen-block-remove-sure.png" alt="REMOVE asks SURE" width="330"><br><sub>REMOVE asks <b>SURE</b> before it removes the effect</sub></td>
</tr><tr>
<td align="center"><img src="../assets/docs/screen-block-power.png" alt="CTL and POWER" width="330"><br><sub>CTL and POWER: slide switches</sub></td>
<td align="center"><img src="../assets/docs/screen-block-back.png" alt="BACK" width="330"><br><sub>BACK: the last control</sub></td>
</tr></table>

## 6. Change the effect of a block

1. Open the block menu. The effect is selected.
2. Push PARA. The list of effects opens in the category of the current effect. A dot shows the current effect.
3. Turn PARA to select an effect. The screen shows two effects at a time.
4. Push PARA to put the effect in the block.

<table><tr>
<td align="center"><img src="../assets/docs/screen-picker-model.png" alt="The effects of a category" width="330"><br><sub>The effects of the category, two at a time</sub></td>
<td align="center"><img src="../assets/docs/screen-picker-category.png" alt="The categories" width="330"><br><sub>The categories (footswitch from the effects)</sub></td>
</tr></table>

To select a different category, push the footswitch. The categories show three at a time, each in its colour. Turn
PARA to select a category and push PARA. **BACK**, at the end of each list, goes back one level.

## 7. CTL mode

In CTL mode, the footswitch switches a group of blocks together. Each preset keeps its own group.

1. Open the menu of a block. Select **CTL**, push PARA, select **ON** and push PARA.
2. Do step 1 again for each block of the group.
3. Set GLOBAL SETTINGS → FOOTSWITCH → **FOOTSW** to **CTL**.
4. Save the preset to keep the group.

When the signal chain is **LARGE**, CTL mode shows only the blocks of the group. Turn PARA to move from one of these
blocks to the next. The size of the blocks changes with the number of blocks in the group:

<table><tr>
<td align="center"><img src="../assets/docs/screen-ctl-one.png" alt="One CTL block" width="330"><br><sub>One block: the full screen</sub></td>
<td align="center"><img src="../assets/docs/screen-ctl-two.png" alt="Two CTL blocks" width="330"><br><sub>Two blocks: half of the screen each</sub></td>
</tr><tr>
<td align="center"><img src="../assets/docs/screen-ctl-three.png" alt="Three CTL blocks" width="330"><br><sub>Three or more blocks: one third each</sub></td>
<td></td>
</tr></table>

If no block is in the group, the chain shows all the blocks. For more data about CTL, refer to
[Control several effects with CTL](User%20Guide.md#control-several-effects-with-ctl) in the User Guide.

## 8. Global settings

Push and hold PARA on a home screen to open GLOBAL SETTINGS. The settings are in five menus: **AUDIO**,
**DISPLAY**, **FOOTSWITCH**, **TAP TEMPO** and **SYSTEM**.

<table><tr>
<td align="center"><img src="../assets/docs/screen-settings.png" alt="GLOBAL SETTINGS" width="330"><br><sub>GLOBAL SETTINGS</sub></td>
<td align="center"><img src="../assets/docs/screen-settings-display.png" alt="DISPLAY" width="330"><br><sub>The DISPLAY menu</sub></td>
</tr><tr>
<td align="center"><img src="../assets/docs/screen-settings-list.png" alt="A setting in a value edit" width="330"><br><sub>A setting in a value edit (blue)</sub></td>
<td></td>
</tr></table>

To change a setting:

1. Select the menu and push PARA.
2. Select the setting and push PARA. The value changes to blue.
3. Turn PARA to change the value.
4. Push PARA.
5. Select **BACK** to go up one level. **BACK** in GLOBAL SETTINGS saves the settings and goes back to the home screen.

The **DISPLAY** menu has these settings:

| Setting | Values | Use |
|---|---|---|
| **HOME** | CHAIN, STOMP | The home screen. |
| **LIST** | PRESETS, SETLIST | What the LIST screen shows (refer to [section 3](#3-the-list-screen-presets-or-songs)). |
| **CHAIN** | SMALL, MEDIUM, LARGE | The size of the signal chain. |
| **BRIGHT** | 0% to 100% | The brightness of the screen. |

The **FOOTSWITCH** menu has these settings:

| Setting | Values | Use |
|---|---|---|
| **FOOTSW** | BLOCK, CTL, A/B | What the footswitch switches on the chain: the selected block (**BLOCK**, the default), the CTL group, or **A/B**: the current preset and the one before it, in turn. This row shows only when HOME is CHAIN. On STOMP it always switches the selected block. |
| **HOLD** | TUNER, BACK | What a footswitch hold does on every home screen: the chain, STOMP and the LIST screen. **TUNER** (default) opens the tuner. **BACK** loads the previous preset, or goes to the previous song part when LIST is SETLIST; the screen stays. |
| **LED ON** | EFFECT, a colour | The footswitch light when the block is on. **EFFECT** (the default) uses the colour of the effect. |
| **LED OFF** | DARK, a dim colour | The footswitch light when the block is off. **DARK** is the default; RED, BLUE, WHITE and EFFECT are dim. |

The footswitch light is off when the selected block is empty.

The other menus use short names on the screen too:

| Menu | On the screen | Values | Use |
|---|---|---|---|
| AUDIO | **INPUT**, **OUTPUT**, **MODE**, **CAB OVR** | dB, %, MONO / STEREO, OFF / ON | Input gain, output level, output mode, cabinet override. |
| AUDIO | **GLOBAL EQ** → **BASS**, **MIDDLE**, **TREBLE** | -12 to +12 dB | The global output EQ (a submenu). |
| AUDIO | **MONITOR** | ON, OFF | Direct monitoring with USB playback. |
| TAP TEMPO | **TAP TEMPO**, **NOTE**, **TARGET**, **TEMPO LED** | OFF / ON, 1/4 / 1/8 DOT / 1/8, BLOCK / ALL, ON / OFF | Footswitch tap tempo. **ALL** sets every tempo effect (the screen then reads **GLOBAL TAP**). |
| SYSTEM | **FW**, **VER**, **BLUETOOTH**, **RESET**, **FACTORY** | | Firmware name, version, BLE MIDI, reset settings, factory reset. |

<table><tr>
<td align="center"><img src="../assets/docs/screen-settings-tap-tempo.png" alt="TAP TEMPO menu" width="330"><br><sub>The TAP TEMPO menu</sub></td>
<td align="center"><img src="../assets/docs/screen-settings-system.png" alt="SYSTEM menu" width="330"><br><sub>The SYSTEM menu: FW, VER, BLUETOOTH</sub></td>
</tr><tr>
<td align="center"><img src="../assets/docs/screen-tap-tempo.png" alt="TAP TEMPO screen" width="330"><br><sub>TAP TEMPO ON: taps on a delay show the tempo</sub></td>
<td></td>
</tr></table>

For what each setting does, refer to [Global settings and tuner](User%20Guide.md#8-global-settings-and-tuner) in the
User Guide.

## 9. Tuner

<p align="center"><img src="../assets/docs/screen-tuner.png" alt="Tuner" width="330"><br><sub>The tuner</sub></p>

Push and hold the footswitch on a home screen to open the tuner (FOOTSWITCH → **HOLD** = **TUNER**, the default). The tuner shows the note and the difference in cents. The bar is
green when the string is in tune. Push the footswitch to close the tuner: the sound fades back in from silence over about a third of a second.

## 10. Screen colours

The colour of a block tells you its category. The same colours are on the website.

| Category | Example tags | Colour |
|---|---|---|
| Overdrive | OD, BST | Yellow |
| Distortion | DST, FUZ | Orange |
| Amp | AMP, NAM | Red |
| Delay | DLY | Turquoise |
| Reverb | REV | Purple |
| Modulation | MOD, TRM, WAH | Pink |
| Dynamics | CMP, NR, EQ | Blue |
| Utility | IR, VOL, GATE | Grey |
| Pitch | OCT, PIT | Green |

## 11. Make the pictures again

The pictures in this guide come from the firmware drawing code. A script compiles this code for the PC, operates
the controls and saves each screen. The script also makes sure that each picture shows the correct screen.

You must have a C compiler (refer to [Build Firmware](Build%20Firmware.md)) and Node.js. Then, from the repository:

```
python tools/doc_screens.py
```

The script writes the pictures to `assets/docs/screen-*.png`.
