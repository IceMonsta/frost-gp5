# Frost website source

The user-facing guide is [Website Guide](../docs/Website%20Guide.md).
Serve this directory over localhost or HTTPS; opening index.html as a file
does not provide a supported Web MIDI connection.

| Files | Responsibility |
|---|---|
| index.html, style.css | Page structure and approved Frost appearance |
| studio.css | Default Frost workbench: horizontal navigation, compact chain cards and selected-block controls; reuses shared theme tokens |
| app.js | Navigation, connection state and serialized transfers |
| model_library.js | Combined model/IR routing, file detection, search and explicit block selection |
| live.js | Live chain, selected-block workbench, drawn-gear skins and preset recall/status |
| pedal.js, store.js | USB-MIDI transport and packed pedal storage |
| ble.js | The same editor protocol over Bluetooth LE MIDI (Web Bluetooth) |
| setlist.js, setlist_view.js | Song library, performance order and browser drafts |
| ir.js | WAV cabinet import and conversion |
| convert_worker.js, converter/ | Browser-local capture conversion |
| native.html, native/ | Captures and cabinets for the experimental native NAM firmware; `convert.js` and `library.js` also serve the editor with the 48 kHz Frost build |
| firmware.js, flasher/ | Image recognition and USB firmware installation |
| sim.js | Demo pedal; no real device writes |
| looper_*.js, metronome*.js, tempo.js, tuner_view.js | Looper, Drums page (click and loops), one shared tempo and the tuner |
| drum_patterns.js | Built-in drum patterns, written for Frost and rendered with the looper's synthesized kit (no samples) |
| dsp_cost.js, effect_usage.js, usage_view.js | DSP load estimate and effect usage counts kept in this browser only |
| effects.json, effects-48k.json | Generated effect/control catalogs: regular Frost and the experimental 48 kHz build |

After changing effect metadata, regenerate effects.json with
`python tools/export_effects.py` from the repository root. After changing
shared JavaScript, keep entry/import cache versions aligned. Browser tests
under tests/js/ check the storage, conversion and flasher behavior.

Documentation images in assets/docs/ are optimized browser screenshots of the
current source. Populated examples use a local documentation fixture with
synthetic names; the normal demo still has no storage. Keep original captures,
fixtures and image-processing tools outside Frost, and update screenshot
captions when a workflow changes. Never use private captures or pedal data.

No firmware, capture or cabinet file is bundled in this directory. The
firmware manifest's file field stays empty for separate beta delivery. The
uploader recognizes registered release hashes after package validation;
custom source builds can have different hashes and identification strings.

The GitHub Pages workflow is manual. Publishing this directory does not
publish the rest of the repository, build output or private assets.
