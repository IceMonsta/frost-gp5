<p align="center"><img src="../assets/branding/frost_logo.webp" alt="GP-5 Frost" width="340"></p>

# Website Guide

[Frost Studio](https://freelender.github.io/frost-gp5/) is the companion editor
for the GP-5. It manages the pedal through USB-MIDI. The pedal can play its
saved presets and setlist without a browser connected.

The screenshots show the current site in the default Frost skin. They are
made by `tools/doc_web_screens.py`, which connects the site to a simulated
pedal (the controller's own code built for the computer) filled with made-up
preset, model and cabinet names; these are not part of **Try the demo**. No
private captures or pedal data are shown, and the **Frost detected** picture
is not a physical detection test. Run `python tools/doc_web_screens.py` again
after changing the site (it needs a C compiler, Node.js and Chrome or Edge).

## Connect or try the demo

**Still using Valeton stock firmware?** The welcome panel starts with
**Install Frost first**, its main blue button. The header also offers
**Install Frost**. Both open **Firmware**. Back up stock presets with
Valeton's editor, close it, then install from that page. **Connect GP-5**
connects the live editor after Frost is installed; it is not required before
installation. The installer still asks you to confirm before writing.

If you have already allowed MIDI/SysEx access, the page checks the connected
pedal for a Frost identity reply when opened or brought back into focus.
When confirmed, it shows **Frost detected on your GP-5** and makes
**Connect GP-5** the main button. The check only reads identity; click Connect
to start editing. It does not prompt for permission on arrival, and a missing
reply keeps the installation guidance without claiming stock was detected.

1. Use desktop Chrome, Edge or Opera. Power the pedal and connect a USB data cable.
2. Close other editors and tabs connected to the GP-5.
3. Open Frost Studio, click **Already installed? Connect GP-5** below the
   installation section (or **Connect GP-5** in the header) and allow MIDI/SysEx access.
4. Wait until the connection status shows the pedal is connected.

If the pedal does not answer the Frost editor, the connection notice offers
**Open Firmware**, alongside reconnect guidance for pedals already running
Frost. A missing reply alone does not confirm that the pedal runs stock firmware.

The status bar distinguishes disconnected, connecting, connected, busy, demo
and error states. During file transfers, wait for the operation to finish
before editing or starting another transfer. If USB disconnects, reconnect
and read the pedal again. Hard reload with Ctrl+Shift+R after a website update.

**Try the demo** opens a simulated live editor without writing a real pedal.
It is useful for exploring the interface, not for judging the sound or testing
real hardware compatibility. Use the connection control to disconnect when
finished. Listen through the GP-5's normal audio output; this editor is not a
USB audio recorder. The release firmware includes USB audio and BLE MIDI,
as described in the [build guide](Build%20Firmware.md);
recording and playback use a computer audio application. BLE MIDI does not
stream phone audio.

<p align="center"><img src="../assets/docs/website-connect.webp" alt="Frost Studio welcome screen with Install Frost first as the main blue button and Already installed? Connect GP-5 below" width="760"><br><sub>First visit: install Frost first; connecting an existing Frost pedal is the secondary action</sub></p>

<p align="center"><img src="../assets/docs/website-frost-detected.webp" alt="Frost detected on your GP-5, with Connect GP-5 as the main blue button and no install prompt" width="760"><br><sub>Frost confirmed: Connect GP-5 becomes the main action (simulated pedal)</sub></p>

## Find your way around

The main navigation has **Editor**, **NAMs & IRs**, **Presets**, **Setlists**,
**Controller** and **Looper**. **Controller** sets up the footswitches of an
M-VAVE Chocolate Plus; [MIDI commands](MIDI%20Command.md#connect-a-controller)
describes it. In the default Frost skin it runs across the
top, with Firmware and About alongside it. Click the **Frost logo** to return
to the Editor from any page. Other skins keep their own navigation layout.
The website header uses a geometric ice-blue Frost monogram.
NAMs & IRs combines captures and cabinets in one library; use its
**Amp models** (or **NAM captures**) **/ Cabinet IRs** switch to choose which list to manage.

The **language** menu beside the status (🌐) chooses the interface language:
English, the default, or Brazilian Portuguese. It starts in your browser's
language when the site has it, and your choice is remembered in this browser.
Effect and knob names, the pedal's menu words and the names you store (songs,
presets, models, cabinets) stay as the pedal shows them. Each language is one
file in `web/lang/`; [its README](../web/lang/README.md) shows how to add one.

The default **Frost** appearance uses a dark workspace with blue selection
outlines, illuminated signal connections, category icons on compact chain cards
and a full control panel for the selected block. The inspector gradient and
its header icon follow that effect's category colour. Input and output markers show
the signal direction on wider screens. Knobs use larger blue value arcs.
The welcome screen separates installation from connecting an existing Frost
pedal or trying the demo. On phones, navigation scrolls horizontally;
the signal chain scrolls horizontally to keep its controls usable. Keyboard
shortcuts appear below the active editor. In demo mode, use **Firmware** in
the navigation to reach the installer.

The **Skin** picker beside it changes the look of the Editor's drawn gear and
panels: **Frost** (the default), **Flat Lite** or **Flat Noir**. Browsers
that previously selected Vintage or Noir now use Frost. It only changes the
website, never the pedal.

Each effect keeps its category colour, the same as on the pedal's
screen: orange overdrive, red distortion, green delay, purple reverb, cyan
modulation, yellow dynamics and EQ, silver utility and cabinet, gold amp and
capture, lime pitch. Frost cards use it on their top edge; bypassed cards use a
muted edge and an **OFF** label. In the drawn-gear skins, stompboxes are painted in it; amp and capture heads and
the cabinet show it on their piping and nameplate, and the tag above each block
carries it too.

## Editor

For a capture with **QUALITY**, the Frost skin shows **STANDARD / ENHANCED**
buttons beside its knobs. They control the same saved parameter as the pedal:
STANDARD uses less DSP; ENHANCED uses 2× oversampling. The selected button also
updates when the setting changes on the pedal. This does not make the converted
capture identical to its source NAM.

<p align="center"><img src="../assets/docs/website-live-editor.webp" alt="Editor: preset arrows and 01 GLASSY CLEAN at top left, a six-effect chain followed by an Add effect card, the NAM block selected with its model selector and knobs, and the Effects list with search and family filters on the right" width="760"><br><sub>Editor: preset selector, free chain, the selected NAM block with its controls, and the Effects list to drag from (simulated pedal, made-up names)</sub></p>

The preset selector is the main control at the top left of the Editor, above
the signal chain. Its **◀ ▶** arrows go to the previous or next
of the 60 slots; between them is the preset now playing. An empty slot loads as an empty
chain: build a sound there and **Save to slot NN** keeps it. (On regular 44.1 kHz Frost
the arrows go from one stored preset to the next.) In the Frost skin,
the bordered **Preset** control has a chevron that turns when its list opens.
Click its name to open
a list of all 60 slots, including **Empty** slots, with a search box (name or
number). The Frost dropdown sits directly beneath the name control at the
same width. A saved slot loads its preset; an empty slot marked **Save here**
opens **Save as…** with that destination selected. Nothing is written until
you confirm the save. ↑/↓, Enter and Esc work from the keyboard. Like **Load**,
the arrows and the list ask first when you have unsaved changes from this page.

The chain strip shows the pedal's blocks (nine; six with older firmware) in input-to-output order. Click a block
to select it; the inspector below shows its controls. Left/right keyboard
arrows also move the selection between blocks.

Over USB, the **IN** and **OUT** meters beside the **Signal chain** title show
the guitar's level at the GP-5 input and the level at its outputs (after VOL),
as peaks in dB below full scale. A thin tick holds the loudest peak for a
moment. The bar turns amber within 6 dB of full scale and red at full scale,
where the output clips. The meters read the pedal's own measurements a few
times a second and pause while a transfer runs. Firmware without them shows
**n/a**.

In the default Frost skin the chain is free: it shows only the loaded effects,
closed up in signal order, followed by one **Add effect** card while a block is
still free. An empty block passes the sound through, so where the pedal keeps
it changes nothing. The **Effects** list on the right of the chain and panel
(below the chain in narrower windows) shows every effect by family, with a
search box, family filters and a **used / total blocks** counter.

A **SPLIT**, **RAINSEL** or **LINESEL** changes where the sound goes, so the
board draws its routes under the blocks. With a SPLIT, the blocks before it
are tagged **A**, the blocks after it **B**, and the RAINSEL that joins them
**A+B**; one rail shows path B leaving the input with the clean guitar, the
other path A going round path B to the join (or to the output). A RAINSEL on
its own gets a **DRY** rail from the input, and a LINESEL an **OUT** rail
straight to the output.

- **Insert anywhere:** drag an effect from the list into the chain. A glowing
  line shows where it goes: before the first block, between any two blocks or
  after the last one. The blocks after it move one place later.
- **Replace:** drop the effect on the middle of a block; the block is outlined
  and marked **Replace**.
- **Click** an effect in the list to add it right after the selected block.

The chain holds at most nine effects. When every block is in use the counter
turns amber and an effect can only replace a block; remove one to insert
another. Inserting loads the effect into a free block and then moves that
block into place, so it needs Frost 32p or later, like reordering. **Undo**
removes an inserted effect again in one step. Removing an effect closes the
gap. After an insert or a move, the pedal's screen lists the effects in the
same order, followed by the free blocks.

In the Frost skin, each loaded effect card has a small **CTL** button at its
top left. Click it to include or remove that block from the preset's footswitch
CTL group without opening its inspector or changing the selected block. The
button and inspector CTL state stay in sync. Firmware without CTL support
shows the button disabled. Save the preset to keep the assignment.

To change the order, **drag a block** onto another position. The other blocks
keep their order and every block keeps its settings. On a touch screen or with
the keyboard, use the inspector's **◀ ▶** buttons or **Alt + ←/→**. Reordering
needs Frost 32p or later; like every live edit it is not saved until you save
a preset.

### Choose and edit an effect

1. Select a block. In the default Frost skin, all of its controls appear in
   the panel below the chain, including MODEL or CAB when applicable. Its
   **ON/OFF** switch affects only that block; **CTL** includes it in the preset's
   footswitch CTL group (requires firmware support). Use the panel's **← →**
   buttons to move it earlier or later, or **Remove** to clear it after confirmation.
   **Replace effect** opens the Effects library. To add an effect, use the
   **Effects** list beside the chain (the **Add effect** card takes you to its
   search box). In the other skins, controls remain on the drawn gear and
   in its **⋯** popover, and clicking an empty block opens the library.
2. In the **Effects library** dialog, search or pick a category, then
   click an effect to load it into the selected block. You can also **drag an
   effect** from the library onto any block. The round **i** in a card's
   corner (and beside each entry of the **Effects** list) tells what the
   effect does and names well-known pedals or plugins it resembles, explains
   the controls that are particular to it (plain ones such as LEVEL or MIX are
   only listed) and gives a tip to start from; the Frost skin also shows the
   description in the block's panel. Those names are only points of
   reference; Frost is not affiliated with their makers.
3. A newly chosen effect starts on (off in Frost 0.3.0 and earlier). Use its
   switch to turn it on or off.
4. Turn its knobs: drag up or down, or scroll on a knob (hold Shift for fine
   steps); double-click a knob for its default; the arrow keys also work on a
   focused knob. Labelled choices are drop-downs. Two-way controls such as TAIL
   use Frost-style switches showing their current value; click or use Space
   on a focused switch. Changes play immediately.
5. Use **Remove** to clear the block after confirming.

Knob drags keep their controls in place while values are sent. Rapid turns
send the latest value, and brief pedal write refusals retry automatically.
Saving or loading waits for queued knob values to finish. A persistent
refusal is reported so you can retry after the pedal's operation ends.

The pedal can refuse an unsupported combination, such as a resource
configuration it cannot accept; the previous block then remains.
When it refuses an effect because the chain would overload the audio processor,
the page shows the same **DSP LIMIT** popup as the pedal's screen (or **CHAIN
TOO BIG** when the effects do not fit its effect memory). Remove an effect or
choose a lighter one. The popup explains why the selected effect cannot be added.
When another block already holds the delay memory the effect needs, the pedal shows
**MEMORY IN USE**; the effect list marks such an effect "Shares with" and names the
same block the pedal names. DIGI, TAPE, BBD and PING can share the delay memory with
one reverb that leaves room for them (see the User Guide). Beside it their TIME knob
keeps its value, but past the room the page shows the longest time with MAX, as the
pedal's screen does (for example "165 ms MAX"); hover it to see why.
Nine blocks do not guarantee that every heavy chain fits the DSP budget.
See the [Effects list](Effects%20list.md) for every effect and its controls,
and the [User Guide](User%20Guide.md) for pedal-side position changes.

### Capture model selector

The **NAM FCM CAPTURE** block has a **MODEL** dropdown showing each position's
number and stored model name. In the Frost skin the selector sits to the left
of the knobs, with MODEL above the centered dropdown. Narrow screens stack it
above the knob row.
MODEL 00 is the built-in default; empty positions
are marked **Empty — default fallback**. Choosing a model changes the live
sound immediately. Save the preset to keep the selection.
Choose **Add a model…** at the end of the dropdown to open the library's
import form for this block.

### Cabinet selector

An IR block has an additional **CAB** selector, laid out like MODEL to the
left of the knobs in the Frost skin. CAB 00 is built in; 01–42
(01–63 with six-slot firmware) refer to imported cabinets. The status explains whether the cabinet is loading,
missing or globally bypassed. An empty/missing custom cabinet uses the built-in
fallback. Uploading a cabinet does not select it automatically.
Choose **Add a cabinet…** in the CAB dropdown to import one for this block.

### Input: guitar or bass

Click **Input** at the start of the signal chain (Frost skin, wider screens) to
see and change GLOBAL SETTINGS → AUDIO → INSTRUMENT: with **BASS**, every amp
and drive that you add from then on starts with INSTR at BASS; **GTR** is the
default. Effects already in the chain and in your presets keep their own INSTR.
The pedal saves it with its global settings. It needs a Frost firmware that has
INSTRUMENT; with an older one the panel says so and keeps the choice off.

### Save your live sound

Live edits change the current sound but are **not stored in a preset**.
Use **Undo / Redo** (Ctrl+Z / Ctrl+Shift+Z) for edits made on this page.
These controls pause during device operations, including saving and storage
transfers. Effect replacement waits until the pedal finishes rebuilding the
block and confirms the requested type before further settings are written.

**Compare** temporarily plays the saved preset; press it again to return to
your edits. To drop your edits, load the preset again from the selector.

To keep edits from the website (Frost 32p or later), **Save to slot NN**
(Ctrl+S) saves directly to the current slot under its existing name. For a
different destination or name, choose **Save as…**, select a preset number,
enter a name (up to 16 characters), and confirm the save. The pedal saves the
sound exactly as its own PRESETS → SAVE does.

On the pedal: open the preset list from the chain's title bar (or the preset
card), then choose **SAVE PRESET**, or a number and **SAVE**. The
[User Guide](User%20Guide.md#save-the-current-sound) has the steps.

Changing presets or switching off before saving discards live edits. A backup
contains stored data, not unsaved live settings.

## NAMs & IRs

<p align="center"><img src="../assets/docs/website-nams-irs.webp" alt="NAMs and IRs library with NAM captures selected: a box to choose or drop files, and four stored captures with Rename and Remove buttons" width="760"><br><sub>NAM captures on 48 kHz Frost: add NAM A2 files, or rename and remove stored ones (simulated pedal, made-up names)</sub></p>

The first list is **NAM captures** on [48 kHz Frost](#48-khz-frost), as in the
picture, and **Amp models** on regular Frost. The steps below describe the
regular Frost list; Cabinet IRs works the same on both.

The library starts with your stored files and a search by name or number.
Click **Add model** or **Add cabinet** to open an import form; **Close** hides
the form and keeps its draft. You can also choose **Import file…** or drop a
file on the page: `.nam` and `.fcm` open Amp models, and `.wav` opens Cabinet
IRs. Training audio is chosen separately inside the NAM conversion form.
Older links to the separate AMP models and Cabinet IRs pages still open the
matching library view.

### Rename a stored model or cabinet

1. Choose **Amp models** or **Cabinet IRs**, then find the stored file by name
   or number.
2. Click that row's **Rename**. The window starts with the current name.
3. Enter a name of up to 15 characters (24 for a NAM capture): letters, numbers, spaces and standard
   punctuation. A blank name cannot be saved; outside spaces are trimmed.
4. Choose **Save** to write the name to the pedal, or **Cancel** / Esc to keep
   the old name. Enter also saves. Saving an unchanged name does not rewrite it.

The model/cabinet stays at the same number with the same audio data, so
presets keep referencing it. Names in the Editor and library refresh after
saving. Storage writes can briefly interrupt audio.

<p align="center"><img src="../assets/docs/website-rename.webp" alt="Rename capture 01 dialog prefilled with CLEAN CAPTURE, with Cancel and Save buttons" width="580"><br><sub>Rename starts with the stored name; Save writes it and Cancel leaves it unchanged</sub></p>

### Use an uploaded file

After writing, **Open Editor** returns to your sound. If you started from a
NAM or IR block, **Use in this block** selects the uploaded file in that block.
It does not turn the block on or save the preset. Save the preset when ready.

### AMP models

This page converts supported **NAM A2 WaveNet** captures to Frost FCM models
and writes ready-made `.fcm` files. Unsupported architectures/layouts are
rejected. The resulting sound is an approximation of the capture; Frost does
not run native NAM on the pedal.

#### Convert a capture

1. Open **NAMs & IRs → Amp models → Add model**, then drop a supported
   `.nam` into the model box or choose it from your computer.
2. Set a name (up to 15 characters) and destination **MODEL** number.
3. Optionally choose the recommended training `input.wav` described by the
   page. **Clear** removes that optional audio selection.
   For an amp-only capture you can also choose a cabinet `.wav` under
   **Bake in a cabinet**: the cabinet is folded into the converted model, so
   the AMP block needs no CAB block after it, which frees a slot and the
   cabinet's DSP load. The model keeps the cabinet's overall tone but not its
   finest detail, so a separate CAB block stays closer to the real cabinet,
   and changing a baked cabinet means converting again. A baked model's name
   gets no `*`, and its quality figure is measured against the capture played
   through that cabinet. **Clear** turns baking off again.
4. Click **Convert** and wait for the progress display. Conversion can take
   several minutes. Keep the tab open; **Cancel** stops conversion.
5. Review the completion message. Optionally click **Download .fcm** (shown
   only after a conversion finishes) to keep the converted model as a file;
   it can be written to any Frost pedal later without converting again.
   Then click **Write to pedal** and confirm the destination. Wait for the
   transfer to finish.
6. Choose **Use in this block** when offered, or select the matching MODEL in
   the Editor's or pedal's **NAM** block. Save the preset.

#### Convert several captures

Drop or choose several `.nam` files at once to fill the **Conversion queue**.
Nothing starts yet: each waiting row has a name box (up to 15 characters,
filled in from the file name) where you can rename it, and you can choose the
training `input.wav` and a cabinet to bake in first if you want them (a
cabinet chosen applies to every capture the queue converts while it is set). Then click **Start conversion**. The captures convert one at a time, in the order
they were added; a capture dropped while the queue runs joins its end, and a
capture already waiting in the form joins first. Captures added after the queue
finished wait for **Convert the rest**. Each row shows its progress, and a
finished row shows how close the result is to the capture. A name can be
changed until its capture starts converting; after that, rename the stored
model on the pedal if needed.

- **Write** (on a row) or **Write all to free MODELs** writes finished models
  to the lowest free MODEL numbers after one confirmation; the queue never
  replaces a stored model. Models that do not fit stay in the queue.
- **Download** (on a row) or **Download all .fcm** saves finished models as
  `.fcm` files, for example to write them later or to another pedal.
- **Cancel** stops the running conversion and moves on to the next capture;
  **Remove** takes a row out; **Clear queue** empties it.

The queue lives in the open tab: keep it open until the models are written or
downloaded. The browser asks before leaving while captures are still waiting
or finished models are not saved.

Conversion runs in browser workers; the selected capture is not uploaded to a
conversion server. A ready-made `.fcm` does not need NAM conversion: select
it, choose its destination and write it when the page enables that action.

MODEL 00 provides the built-in/default behavior; user model positions are
01–63. The **On the pedal** list shows stored models. **Download** saves a
stored model as an `.fcm` file, for example to move it to another pedal or
keep it before replacing it. **Remove** deletes the selected file after
confirmation. Presets reference numbers: replacing or
removing a model affects every preset using that number. A missing model
uses the default rather than restoring the deleted capture.

The page and the pedal both check a model's values before using it. An `.fcm`
whose filter or saturation values are unusable (for example a damaged or
hand-edited file) is refused with "AMP model values are unusable"; convert the
capture again. If such a file is already stored, that MODEL plays the default
model instead.

### Cabinet IRs

<p align="center"><img src="../assets/docs/website-cabinet-library.webp" alt="NAMs and IRs library with Cabinet IRs selected, named cabinet slots, Add cabinet and Rename actions" width="760"><br><sub>Cabinet IRs uses the same search, import and management layout (simulated pedal, made-up names)</sub></p>

1. Open **NAMs & IRs → Cabinet IRs → Add cabinet**, then drop a cabinet
   `.wav` into the import box.
2. Read the parsed-file information, enter a name (up to 15 characters) and
   choose **CAB 01–42** (01–63 with six-slot firmware).
3. Click **Write to pedal**, confirm any replacement and wait.
4. Choose **Use in this block** when offered, or select an IR block in the
   Editor and choose that CAB number. Enable
   the block and save the preset on the pedal.

The importer accepts supported WAV sample formats/rates and mono/stereo
input, converts to mono 44.1 kHz and prepares a 512-tap cabinet response.
This is for short cabinet responses, not preserving long room/reverb tails.
CAB 00 remains built in and is not a writable user position.

The stored list offers **Rename**, **Download** and **Remove**. **Download** saves the
cabinet as it is stored on the pedal: a mono 44.1 kHz, 32-bit float `.wav`
of 512 samples. Importing that file again gives the same cabinet; it is not
the original, longer WAV. Replacing a CAB changes every preset
referencing it; deleting it leaves those references with built-in fallback.
If a cabinet seems bypassed, check the block switch and the pedal's Global
**CAB OVERRIDE** setting.

### Experimental native NAM page

A GP-5 with the [experimental native NAM image](Build%20Firmware.md#experimental-frost-native-nam-image)
uses its own page, `native.html`, over USB in Chrome or Edge. The regular editor
points there when it finds that firmware.

1. Click **Connect by USB** to see the stored captures and cabinets.
2. Choose or drop NAM A2 `.nam` files and cabinet `.wav` files. They are
   converted in the browser. A cabinet is shortened to 10.7 ms, and the page
   shows how much of its energy that keeps.
3. Check the name and slot, then click **Load to pedal**. The first empty slot
   is suggested. If you choose a slot in use, the button says **Replace slot**.
4. Click **Use** to play a file. **Remove** asks first.

There is room for 30 captures and 20 cabinets. Keep the pedal connected while a
file loads. If loading is interrupted, the slot keeps the file it held before.

### 48 kHz Frost

The website serves both regular Frost (44.1 kHz, converted FCM models) and
[48 kHz Frost](Build%20Firmware.md#6-build-frost), and recognizes which one the pedal runs.
The model pages above are for regular Frost. With 48 kHz Frost these parts change:

- The NAM block plays the capture and the IR block the cabinet. A chain takes one
  of each, and the IR block stays right after the NAM: moved elsewhere, it goes back.
- A NAM block has a **CAB** list and cab controls of its own only in a full preset of
  an earlier 48 kHz build. Replace another effect with an IR block to move the cab there.
- The DSP percent of the NAM block covers only its share of the audio processor.
  The capture runs on the pedal's second processor, which it does not count.
- **NAMs & IRs** shows **NAM captures** in place of the AMP models: NAM A2 `.nam` files,
  with room for 55. **Cabinet IRs** is the same CAB 01–42 list as on regular Frost, with
  the same files.
- Preset files and backups include the captures and cabinets they use. A preset from
  regular Frost opens with its NAM block off and without a capture. A
  48 kHz preset does not open on regular Frost.

Earlier 48 kHz test builds stored captures and cabs differently. The website asks you to
update them. Captures and presets stay on the pedal. Cabs 43–62 of those builds are not
kept: add the `.wav` files again under **Cabinet IRs**.

## Presets

<p align="center"><img src="../assets/docs/website-presets.webp" alt="Presets page: backup and import cards at left, the 60 slots on the GP-5 with chain colours and amp in the middle, and preset 01 GLASSY CLEAN selected at right with its chain, Open in Editor, Export, Duplicate to, move and delete buttons" width="760"><br><sub>Presets: the pedal's 60 slots, with the selected preset's chain at right (simulated pedal, made-up names)</sub></p>

**On GP-5** lists the 60 preset slots stored on the pedal, not a separate
browser preset bank. Each row shows the chain as coloured squares and the amp
it plays; the preset now playing is marked **Active**. **All / Used / Empty**
and the filter box (name or amp) narrow the list.

Click a row to see that preset at the right: its chain with each block's main
value, and these actions:

- **Open in Editor** (or double-click the row): load the preset and go to the
  Editor. Unsaved live edits are replaced; the page asks first when it knows
  you edited from this page. Close the tuner and finish file transfers first.
  Edits made only on the pedal cannot be detected by the page.
- **Rename** (the pencil beside the name): up to 16 characters.
- **Export:** save the preset as a `.frostpreset` file, for sharing or
  keeping single sounds. The file also contains the AMP models (NAM) and
  cabinet IRs the preset plays, so it is complete on another pedal.
- **Duplicate to…:** copy it to another slot (asks before replacing one).
- **↑ / ↓:** swap it with the slot above or below.
- The bin deletes it after confirmation.

An empty slot offers **Import preset here**.

Tick the boxes (Shift+click for a range, Ctrl+click for one more) to
**Export** or **Clear…** several presets at once, or **Move to…** a single one.
To reorder, drag rows (or Alt+↑ / Alt+↓) with **All** shown and no filter: the
new order waits in a bar above the list until you choose **Send to pedal**, or
**Discard** to drop it. **Back up now** at the top saves a backup like
**Back up everything**.

A preset file holds the chain, order and every setting, plus a copy of each
user AMP model and cabinet it uses (as stored on the pedal: the converted
model and the prepared 512-tap cabinet, not the original `.nam` or `.wav`).
The built-in MODEL 00 and CAB 00 are not included.

To **import** a preset file, choose the destination in **Import into**, then
**Import preset** and the file. Importing to a used number replaces that preset
after confirmation. When the file contains AMP models or cabinets, the same
window asks where to store each one, with a list of MODEL 01–63 or CAB 01–42 that
shows what each number holds now:

- **already here:** this number holds the identical file. It is not written
  again; the preset simply uses it. This is chosen automatically when found.
- **empty:** the file is written there. Its original number is suggested if
  empty, otherwise the first empty number.
- **replace:** the stored file is overwritten. Every preset that uses that
  number changes sound, so choose this only on purpose.

The preset is renumbered to play the files from the numbers you chose. The
files are written first and the preset last; if a file cannot be written, the
preset is not imported. Two files of the same kind cannot share a number.

Preset files from older website versions contain no AMP models or cabinets.
They import as before: the preset uses whatever this pedal has at its MODEL
and CAB numbers, or the built-in cabinet and default model when those numbers
are empty. The import window lists such numbers. A preset with three or more
IR blocks keeps its cabinet choice only for the first two, as on the pedal.

Song parts reference preset numbers. Reordering, replacing or deleting a
preset changes what those parts play. Check your setlist after reorganizing.
To save live edits, use **Save to slot** or **Save as…** in the Editor, or the on-pedal
controls described in the [User Guide](User%20Guide.md). MIDI controllers can also recall patches and
control every effect: see [MIDI commands](MIDI%20Command.md).

### Effect usage

**Effect usage**, at the top of the Presets page, shows which effects your stored
presets use. It counts the presets the page has already read, here in the
browser: nothing is written to the pedal and nothing is sent anywhere.

- **By family**: for each effect family, how many of its effects appear in a
  preset, and in how many presets.
- **Most used**: every effect found, the most used first, with how many presets
  have it and in how many it is switched on. Open a row to see those presets.
- **In presets, always switched off**: effects that sit in presets but are off
  in every one of them.
- **In no preset**: the effects no preset uses, by family.

**Only blocks switched on** counts a block only when it is on in the preset.
**Download CSV** saves the table for a spreadsheet. The counts show what your
sounds are built from, not how long you played each one. **Back to presets**
returns to the list.

After you connect, the website asks once whether to share anonymous effect
usage. With your yes it adds 1, once per browser, to public counters
(`tools/telemetry/`): one for people, one for your firmware version and one for
each effect your presets use or switch on. No id, preset names, files or knob
values are sent. The checkbox on **Effect usage** turns it off again. Everyone's
counts are on the website's `stats.html` page, with **Download CSV**.

### Back up everything

Click **Back up everything** and keep the downloaded `.frostbackup` file.
It contains stored presets, AMP models, IRs, global settings and songs/setlist.
Use a dated backup before firmware updates or large reorganizations.

### Restore backup

Choose **Restore backup**, select a Frost backup and read the confirmation.
Restore replaces pedal data with the backup's contents; back up the current
state first. Wait for completion and restart after restoring global preferences.
A Frost backup is neither a firmware image nor a Valeton preset backup.

## Songs & setlist

There are two separate things: a **song library** of named parts and a
**performance order** that arranges songs on the pedal.

1. Save the presets your parts will use.
2. Open **Setlists**. To preserve an existing pedal library, start with
   **Read from pedal**. Confirm only if you want to replace the browser draft.
3. Click **New song**, enter its name and name its first part.
4. Choose a saved preset number for each part. **Add part** creates another
   part; the up/down controls reorder parts and **Remove** removes one.
5. Click **Add to setlist**. A library song alone is not in performance order.
6. Name the setlist. Use its up/down controls to arrange the performance order.
   **Remove** here removes an order entry, while **Delete song** removes the
   library song and its entries. A song can appear in the order more than once.
7. In the **Setlist** panel click **Save setlist to pedal**, confirm and wait
   for the display to refresh.
8. On the pedal choose GLOBAL SETTINGS → **DISPLAY → LIST → SETLIST**, then **BACK** two times to save.
   The song card is the LIST screen, before block 1 of the chain.

**Remove setlist from pedal** (in the Setlist panel) deletes the songs and
setlist stored on the pedal after confirmation; its song card then shows
NO SETLIST. Presets and global settings are kept, and the browser draft
stays so you can save it again.

**Export songs** saves the browser library/order as JSON. **Import songs**
replaces the browser draft after validation/confirmation; it does not write
the pedal until you choose Save setlist to pedal. Drafts also persist in this browser's
local storage. Other browsers/computers have separate drafts.

Limits: up to 64 library songs, 16 parts per song and 64 performance entries,
subject to the shared byte limit shown on the page. Use the usage indicator
and validation message when a large library does not fit. There is one active
setlist on the pedal; exported JSON files can keep alternatives.

## Looper

**Looper** loops with the GP-5 as your USB audio interface: the pedal's USB input
brings your finished tone (after Frost's effects) and the pedal mixes what the page
plays into its outputs, so loops keep your sound and you play over them through
the same amp. Choose **Start audio** with the GP-5 on USB (Chrome, Edge or Opera)
and pick the GP-5 for input and output.

- Four tracks in sync, with unlimited undo and redo per track, click-free joins
  and correction of the USB delay (adjust it under Timing correction).
- Count-in, tap tempo, loops snapped to whole bars and a metronome; new tracks
  start on the next bar and can be 1, 2, 4 or 8 times the loop.
- Per track: reverse, half speed, a filter, mute, decay while overdubbing and a
  fade when stopping.
- **Sections A, B and C** (verse, chorus, bridge), switched at the end of the loop.
- A **drum machine**: nine synthesized pieces on a 16-step grid per bar, ready
  beats (including blues and shuffle with adjustable swing). In **drum mode** the
  footswitches play the pieces and record the pattern.
- Export the mix or the tracks as WAV, and save or open the session in this
  browser.

With the M-VAVE Chocolate Plus set up on the Controller page, **B+C** pressed
together switch between Effects mode (presses go to the GP-5) and Loop mode (they
play the looper; loops keep running in Effects mode). Give B+C an action on the
Controller page first: that makes B and C report themselves as a pair. While the
looper's audio is on, B+C only switch the mode and the GP-5 does not run that
action; a B or C press on its own reaches the GP-5 0.1 s later than usual. With
the audio off, B+C run their action on the GP-5. The GP-5 shows the looper on its
footswitch light and screen (CC 42 to 44 on channel 16, see
[MIDI commands](MIDI%20Command.md)).

The three buttons at the top of the Looper page choose the mode too:

- **Effects**: the footswitches do what the Controller page set; loops keep
  playing.
- **Loop**: the footswitches play the looper.
- **Drums**: A, B and C play the drums of the set shown, D changes the set and
  holding D goes back to Loop mode. Holding **D** in Loop mode enters it too.

Below them the page draws the controller, with what a press, a double press and
a 2-second hold of each footswitch do in the mode shown, as the looper stands
now: A says Record, Overdub or Play for the selected track, and D taps the tempo
until there is a loop. In Loop and Drums mode, clicking a footswitch there plays
it like the real one (hold the mouse button 2 seconds for a hold).

**Tuner** shows the note of the guitar that comes in from the GP-5 over USB,
with how many cents it is off, so you can tune while looping without looking
down at the pedal. It starts the audio if it is off and reads notes down to
about 40 Hz (A1 on a 7-string in drop A, F#1 on an 8-string).

**Drums** is a click and a drum loop player outside the Looper. Its library has
26 patterns in 4/4 and 3/4 (rock, funk, shuffle, bossa, waltz and more), each
with its own tempo and swing. They are written for Frost and played by the
looper's synthesized kit, so adding one makes the loop in the browser and
nothing is downloaded. You can also add your own loops.

## Firmware

Use this page to select a local `.bin`, review its identity/sections and
confirm installation. A bundled Install Frost button is available only when
that site copy includes a firmware download. The installer also accepts the
correct official Valeton image you supply for restoring stock firmware, and
warns that Valeton's firmware erases the NAM files stored in the pedal.

<p align="center"><img src="../assets/docs/website-firmware.webp" alt="Firmware page explaining that stock-firmware users can install directly without connecting the editor first" width="760"><br><sub>Install from stock firmware here; this local source copy has no bundled firmware, so it shows the file-based installation path</sub></p>

Follow the [Installation Guide](Installation%20Guide.MD) for backups,
installation, verification and recovery. Keep power/USB connected until the
operation finishes; the progress log reports section writes and restart.

## About

The About page describes Frost, credits the project it builds on and provides
the Ko-fi support link (ko-fi.com/freelender). It does not change pedal data.

### Report a bug

The bug button in the top bar (and **Report a bug** on the About page) makes a
short report: this website's version, the pedal's firmware version, how the
pedal is connected (USB, Bluetooth, the demo or not at all), your browser and
system, the interface language and skin, and what you write about the problem.
It holds no preset names and no files. **Open a GitHub issue** opens a new issue
on the project's GitHub with all of it filled in (GitHub asks you to sign in);
**Copy info** copies the same text to send another way. **Full diagnostic
report** opens the longer report below.

### Diagnostic report

When something does not work as expected, choose **Diagnostic report** on the
About page (the Controller page links to it too). The website reads what it can:
its own version and your browser, the pedal's firmware, status and chain, the
last MIDI messages the pedal received (also from a controller on its USB HOST
port, and what came before the website connected), the controller's setup and
the page's errors. Say what happened, choose **Copy** and paste the report into
a new GitHub issue. Nothing is sent by itself, and the report holds no personal
data beyond your browser version. Keep the pedal on between the problem and the
report: it keeps the MIDI messages in memory until it is switched off.

## Quick troubleshooting

| Symptom | Action |
|---|---|
| Connect fails | Check desktop browser, data cable, MIDI/SysEx permission and competing editors |
| Controls disabled | Connect the pedal and wait for any current transfer |
| Edits disappear | Use Save to slot or Save as… in the Editor, or SAVE PRESET in the pedal's preset list |
| Model conversion rejected | Check that the capture is a supported NAM A2 layout |
| Uploaded cabinet not heard | Select its CAB in IR, enable the block, disable CAB OVERRIDE |
| NO SETLIST on the pedal | Add songs to performance order and Save setlist to pedal |
| Unexpected cached behavior | Hard reload and reconnect |

Storage writes can briefly interrupt sound. Prepare files and settings before
performance; preset/part recall is the performance workflow.

MODEL and CAB storage writes, including renames, retry temporarily refused
flash erase/program requests up to eight attempts with short delays.
Data is read back before committing the new
file. If an upload still reports `program failed at 0x...` or `erase failed`,
keep the full error and firmware version for a bug report. During replacement,
the previous stored copy is retained until the new data and header are verified.


## Publish and deploy this editor

The maintainer's release and GitHub Pages steps are in
[Build Firmware → Publish a preview release and deploy GitHub Pages](Build%20Firmware.md#10-publish-a-preview-release-and-deploy-github-pages).
The manual Pages workflow can bundle the single verified release image by
its GitHub tag, enabling **Install Frost**. Selecting a local `.bin` remains
available. Website deployment does not update a connected pedal.

## Connect by Bluetooth

The editor also connects over Bluetooth LE in Chrome or Edge on a computer or
Android (not on iPhone or iPad). On the GP-5 turn on **SYSTEM > BLUETOOTH**,
open the page, press **Bluetooth** and choose **Frost**. It is slower than USB.
Firmware installation still needs a USB cable.
