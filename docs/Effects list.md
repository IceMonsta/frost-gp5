<p align="center"><img src="../assets/branding/frost_logo.webp" alt="GP-5 Frost" width="340"></p>

# Frost Effects List

Every effect and amp in Frost, with its label on the pedal, its controls and
the pedal or amp that inspired its sound.

[Overdrive](#overdrive) · [Distortion](#distortion) · [Delay](#delay) ·
[Reverb](#reverb) · [Modulation](#modulation) · [Dynamics / EQ](#dynamics--eq) ·
[Utility / Cab](#utility--cab) · [Amp / Capture](#amp--capture) · [Pitch](#pitch) ·
[Common controls](#common-controls) · [Tips](#effect-specific-tips)

These are Frost's own DSP models, not exact or manufacturer-endorsed
reproductions. Select an effect on the pedal or the website to see its controls
and units; start from the defaults and change one control at a time.

All product and company names mentioned in this list (for example Boss,
Roland, Ibanez, Electro-Harmonix, MXR, Dunlop, Fender, Marshall, Vox, Mesa/Boogie,
EVH, Fulltone, Keeley, Klon, ProCo, Dallas, Shin-ei, Valeton and GP-5) are
trademarks of their respective owners. They are used only to describe the
sound a Frost model was inspired by. Frost is an independent project and is
not affiliated with, endorsed or sponsored by any of them. Frost's models are
its own DSP and are not exact reproductions.

## Overdrive

| Label | Sound / function | Controls | Inspired by |
|---|---|---|---|
| DRIVE | Overdrive | GAIN, TONE, VOL | — |
| SCREAM | Screaming Mid OD | DRIVE, TONE, LEVEL, MODEL, INSTR (GTR / BASS) | Ibanez Tube Screamer TS808/TS9 |
| BLUESY | Bluesy Crunch OD | GAIN, TONE, LEVEL, INSTR (GTR / BASS) | Boss BD-2 Blues Driver |
| HORSE | Golden Horse OD | GAIN, TREBLE, OUTPUT, INSTR (GTR / BASS) | Klon Centaur |
| BREAK | British Breakup OD | GAIN, TONE, VOLUME, MODE (OD / BOOST / DIST), INSTR (GTR / BASS) | Marshall Bluesbreaker pedal, Analog Man Duke of Tone |
| OBSESS | Obsessive Drive | DRIVE, TONE, VOLUME, PEAK, INSTR (GTR / BASS) | Fulltone OCD |
| YELLOW | Super Yellow OD: a screamer-style mid drive with more gain and asymmetric clipping, a little brighter and tighter | DRIVE, TONE, LEVEL, INSTR (GTR / BASS) | Boss SD-1 Super Overdrive |
| RANGER | Treble Ranger Boost | BOOST, RANGE, LEVEL | Dallas Rangemaster |
| GAIN | Gain / Boost: -24 dB cut to +24 dB boost (0 = unity), BRIGHT adds a treble lift; merges the old Input Gain and Clean Boost | GAIN, BRIGHT | — |
| TAPESAT | Tape Saturator: record pre-emphasis, a magnetic saturation with flux memory, playback de-emphasis, an 85 Hz head bump and gap loss; DRIVE sets the record gain, BIAS the even-harmonic/compression balance, TONE the top-end loss, MIX dry vs tape (no echo, no delay memory) | DRIVE, BIAS, TONE, MIX, LEVEL | — |
| CLEARDRV | Transparent OD: a transparent overdrive that sums the clean guitar with a soft-clipped, gained copy of it, so the clean part never goes away; BASS mixes the 180 Hz lows back in, TREBLE is an output low-pass (1.2–14 kHz), and MODE picks the clipper: CLEAR symmetric, ASYM biased for even harmonics, RAY a hotter, brighter voice with more bass | GAIN, BASS, TREBLE, LEVEL, MODE (CLEAR / ASYM / RAY), INSTR (GTR / BASS) | Paul Cochrane Timmy; Vemuram Jan Ray (RAY mode) |
| BASSDRV | Bass Drive: adapted from Airwindows BassDrive; a bass overdrive in four bands, each driven on its own and summed into one last soft clip, in the spirit of a SansAmp-style bass preamp. PRESENCE drives the very top (it comes in hard past about 80), HIGH, MID and LOW drive their own bands, DRIVE pushes the sum into the last clip, LEVEL is the output (50 = as the original, 100 = +6 dB). Mono, its own small state (no workspace) | PRESENCE, HIGH, MID, LOW, DRIVE, LEVEL | Airwindows BassDrive |
| FREQOUT | Harmonic Feedback (PITCH): controlled amp feedback in the spirit of the DigiTech FreqOut. Hold a note and, after ONSET, a singing harmonic of it swells in. GAIN is the harmonic's level and drive (0 = off), ONSET the swell time (40 ms to 1.8 s), TYPE the harmonic (SUB, 1ST, 2ND, 3RD, 5TH, NAT LO, NAT HI), DRY OFF leaves only the harmonic (EBow-like). Mono, no workspace. |

## Distortion

| Label | Sound / function | Controls | Inspired by |
|---|---|---|---|
| ORANGE | Orange Box Dist | DIST, TONE, LEVEL | Boss DS-1 |
| MOUSE | Mouse Distortion | DIST, FILTER, VOLUME, CLIP (STD / TURBO / DIRTY), INSTR (GTR / BASS) | ProCo RAT |
| PLUS | Plus Distortion | DIST, OUTPUT, INSTR (GTR / BASS) | MXR Distortion+ |
| MEGA | Mega Metal Dist: high-gain distortion with an active EQ; LOW, MIDDLE and HIGH are ±15 dB and MID FREQ (200–5000 Hz) moves the MIDDLE band | DIST, LOW, MIDDLE, MID FREQ, HIGH, LEVEL, INSTR (GTR / BASS) | Boss MT-2 Metal Zone |
| SAW | Swedish Saw Dist: hard-clipped distortion with a "color mix" EQ; LOW boosts around 100 Hz, HIGH around 1–2 kHz, 50 is flat; both at 100 is the classic Swedish death-metal "chainsaw" | DIST, LOW, HIGH, LEVEL, INSTR (GTR / BASS) | Boss HM-2 Heavy Metal |
| FACE | Round Face Fuzz | FUZZ, VOL, BIAS, INSTR (GTR / BASS) | Dallas Arbiter Fuzz Face |
| BIG PI | Big Pi Fuzz: two clipping stages; TONE in the middle scoops the mids | SUSTAIN, TONE, VOLUME, INSTR (GTR / BASS) | Electro-Harmonix Big Muff Pi |
| BLAST | Blast Fuzz, three MODEs: BOOST (clean-ish 0 to +20 dB boost), I (classic fuzz) and II (more gain, scooped mids); BASS and TREBLE are ±12 dB with 50 flat | GAIN, BASS, TREBLE, LEVEL, MODE, INSTR (GTR / BASS) | Boss FZ-2 Hyper Fuzz |
| CLIPPER | Clipper Dist: three plain clippers with anti-aliasing, picked by TYPE: TANH (soft, odd and even harmonics), CLIP (symmetric hard clip, a flat top) and HEAVY (tight low end, two hard-clip stages, the most compressed); DRIVE up to +36 dB (HEAVY +48), TONE a low-pass from 1.5 to 12 kHz, LEVEL 50 = unity; about 0.8 TAPE of DSP | DRIVE, TONE, LEVEL, TYPE (TANH / CLIP / HEAVY), INSTR (GTR / BASS) | — |
| OCTAVIA | Octave Up Fuzz: the guitar is folded over by a rectifier, which doubles its pitch, and pushed into a fuzz; OCTAVE goes from the plain fuzz (0) to the octave alone (100); clearest with single notes above the 12th fret on the neck pickup, chords growl | DRIVE, OCTAVE, TONE, LEVEL, INSTR (GTR / BASS) | Roger Mayer Octavia |
| FRACTURE | Fracture Folder: a wavefolder adapted from Airwindows Fracture2; past THRESH the wave folds back on itself instead of clipping, so DRIVE adds new, shifting overtones rather than more squash; FRACTURE adds up to four stages that fold harder and harsher, TONE is an output low-pass, MIX blends the clean guitar back in | DRIVE, FRACTURE (OFF / 1 / 2 / 3 / 4), THRESH, TONE, MIX, LEVEL | Airwindows Fracture2 |
| CRUSH | Bit Crusher: fewer BITS and a lower RATE (kHz) sound harsher | BITS, RATE, MIX | — |

The overdrive, distortion and fuzz models use anti-aliased clipping, so high
notes at high gain stay free of the harsh "fizz" that plain digital clipping
adds. The very top octave (above about 8 kHz) is a touch softer.

## Delay

| Label | Sound / function | Controls | Inspired by |
|---|---|---|---|
| DELAY | Mono Delay | TIME, REPEAT, MIX | — |
| DIGI | Digital Delay | E.LEVEL, F.BACK, TIME, HOLD, FOOT, TAIL | Boss DD-3 |
| BBD | Bucket Brigade Delay | RATE, ECHO, INTENS, TAIL | Boss DM-2 |
| TAPE | Tape Echo; QUALITY HQ (default) or STD, darker for about two thirds of the DSP | TIME, REPEAT, MIX, WOW, AGE, DRIVE, TAIL, QUALITY | — |
| PING | Ping Pong Delay: stereo, echoes alternate left and right (WIDTH sets the spread); plays as a mono delay with OUTPUT MODE MONO or when an amp, drive, cab, pitch or dynamics block follows it | TIME, F.BACK, E.LEVEL, WIDTH, TAIL | — |
| DUALECHO | Dual Echo: two separate delays side by side. In stereo A plays only left and B only right; in mono both, each at half level. TIME 20–915 ms; QUALITY HQ is brighter but stops at 457 ms | TIME A, TIME B, FBACK A, FBACK B, TONE, MIX, TAIL, QUALITY | Valeton GP-200 Dual Echo |

**TAIL** (DIGI, BBD, TAPE, DUALECHO, SPACE, SPRING; OFF by default): with TAIL ON the
echoes or reverb ring out when you switch the effect off; with TAIL OFF it
stops at once. See [Delay and reverb tails](User%20Guide.md#delay-and-reverb-tails).

## Reverb

The reverbs cut the lowest bass from the reverb sound only (your dry guitar is
untouched), so the tail stays clear. SPRING has a short tank (about 1.8 s);
DWELL drives the tank rather than lengthening it.

SPACE has four MODEs: ROOM, HALL, PLATE and MOD. They cost different amounts of
DSP (ROOM and HALL least, MOD most), so a heavy chain may refuse a costlier mode
with DSP LIMIT. Its old SHIMMER mode is gone: the SHIMMER pedal does that sound.
A preset saved with it loads as HALL. MIX sets how much reverb is added; your dry
guitar stays at full level, as with SPRING.

A MODE change or chain reconfiguration restarts SPACE's reverb history,
including with TAIL ON.

| Label | Sound / function | Controls | Inspired by |
|---|---|---|---|
| REVERB | Mono Reverb | DECAY, TONE, MIX, QUALITY (STD: lighter DSP, slightly darker tail / HQ: full rate) | — |
| SPACE | Space Reverb 4 Modes | MIX, TONE, TIME, MODE, TAIL | Boss RV-6 |
| SPRING | Tube Spring Reverb | DWELL, MIX, TONE, TAIL | Fender 6G15 reverb unit |
| SHIMMER | Shimmer Cloud Reverb: a dense reverb whose tail climbs an octave each time round and blooms into a high pad (SHIMMER sets how much octave, 0 = a plain reverb); CLOUD ON turns the octave off for a soft, slowly drifting wash (SHIMMER then sets how far it drifts); uses the delay memory, so it cannot share a chain with DELAY or another reverb on it; DIGI, TAPE, BBD or PING can follow it with TIME up to about 305 ms (QUALITY HQ: 165 ms); about 1.5 TAPEs of DSP (QUALITY HQ: a steadier, cleaner octave, about the same DSP; CLOUD: no more DSP than the octave, not measured on the pedal yet) | DECAY, SHIMMER, MIX, TONE, SIZE, TAIL, QUALITY (STD / HQ), CLOUD (OFF / ON) | — |
| FREEZE | Freeze Pad: HOLD ON freezes 186 ms of the guitar and plays it as a smooth, sustained pad (random grains, a diffused and gently moving cloud, TONE low-pass, wider in stereo) while you keep playing over it at full level; RISE and FALL fade the pad in and out; STACK layers each new freeze on the one still sounding; uses the delay memory, so it cannot share a chain with DELAY or SHIMMER; DIGI, TAPE, BBD or PING can share it with TIME up to about 200 ms | HOLD (OFF / ON), RISE, FALL, TONE, LEVEL, FOOT (BYPASS / LATCH / MOMENT), STACK (OFF / ON) | — |
| PAD | Synth Pad: FREEZE's pad at half rate (22 kHz) with two more controls. AUTO ON makes a new pad from every note you pick (100 ms after the attack, crossfading from the last one), so the pad follows your playing with no footswitch; HOLD ON keeps the pad that is sounding. SWEEP moves a resonant low-pass over the pad with an LFO (SPEED 0.05 to 5 Hz); SWEEP 0 is no filter. Uses the delay memory, so no delay can share the chain with it (not even DIGI, TAPE, BBD or PING) | HOLD (OFF / ON), RISE, FALL, TONE, LEVEL, FOOT (BYPASS / LATCH / MOMENT), STACK (OFF / ON), AUTO (OFF / ON), SWEEP, SPEED | Electro-Harmonix Superego |
| REVERSE | Reverse Reverb: each note comes back as a wash that swells up over TIME (100–650 ms) and stops dead, the dream-pop / shoegaze sound; TIME follows tap tempo (halved on a slow beat, so it stays in time); SHAPE goes from a gated reverb (0) to a steep reverse swell (100); no feedback; QUALITY STD (default, about 0.6 TAPE of DSP) or HQ (denser, brighter, about 1.15 TAPE); uses the delay memory, so it cannot share a chain with DELAY, SHIMMER or FREEZE; DIGI, TAPE, BBD or PING can share it with TIME up to about 630 ms (QUALITY HQ: 258 ms) | TIME (ms), SHAPE, MIX, TONE, QUALITY | — |
| LOFI | Lo-Fi Tape Reverb: a dark, warm reverb on a worn tape; WEAR adds wow, flutter, saturation in the tail and (above 30) hiss that follows the tail; TONE from muffled cassette to warm tape; STEREO wide, mono compatible; uses the delay memory, so it cannot share a chain with DELAY, SHIMMER, FREEZE or REVERSE; DIGI, TAPE, BBD or PING can share it with TIME up to about 630 ms; about 1.0 TAPE of DSP in QUALITY STD (the default), 1.1 in HQ | DECAY, WEAR, TONE, MIX, SIZE, TAIL, QUALITY | — |
| VERBITY2 | Verbity2 Reverb: five serial Householder groups (Airwindows Verbity2 port, MIT) running at 24,000 Hz (12,000 Hz in STD) on the delay memory; SIZE room size, DECAY regeneration, TONE brightness, MIX dry/wet; stereo spread in STEREO output mode; uses the delay memory, so it cannot share a chain with DELAY, SHIMMER, FREEZE, REVERSE or LOFI; DIGI, TAPE, BBD or PING can share it with TIME up to about 605 ms in STD (70 ms in HQ); about 3.8 TAPEs of DSP in HQ, about 1.3 in STD | SIZE, DECAY, TONE, MIX, TAIL, QUALITY (HQ / STD: STD is a lighter tank at 11,025 Hz for about a third of the DSP) | Airwindows Verbity2 |
| DUCKVERB | Ducking Reverb: a hall reverb that ducks while you play and blooms in the pauses; DECAY the hall's RT60 (0.4 – 12.8 s), TONE its damping, DUCK how far the reverb drops under your playing (100 = about −22 dB, never muted), RELEASE how slowly it comes back (60 ms – 1.5 s), MIX dry/wet; stereo spread in STEREO output mode; uses the delay memory, but with no REVERB, SPACE or SPRING in the chain it moves to the reverb memory beside any other delay-memory effect (same sound); DIGI, TAPE, BBD or PING can share the delay memory with it at their full TIME; about 1.1 TAPE of DSP | DECAY, TONE, DUCK, RELEASE, MIX, TAIL | — |
| CLEARCOAT | ClearCoat Room: a very dense, short studio room (Airwindows ClearCoat port, MIT): sixteen delay lines in four Householder groups on the delay memory; SELECT picks one of the original's 17 rooms, from a 96 seat room (5 to 51 ms) through clubs and theatres to a 1541 seat hall (24 to 203 ms); MIX dry/wet; stereo spread in STEREO output mode; uses the delay memory, so it cannot share a chain with DELAY, SHIMMER, FREEZE, REVERSE, LOFI or VERBITY2; DIGI, TAPE, BBD or PING can share it with TIME up to about 560 ms in STD (120 ms in HQ); QUALITY STD (default, 24,000 Hz, about 1.6 TAPEs of DSP) or HQ (48,000 Hz, about 3.0 TAPEs) | SELECT, MIX, TAIL, QUALITY (STD / HQ) | Airwindows ClearCoat |

## Modulation

| Label | Sound / function | Controls | Inspired by |
|---|---|---|---|
| CHORUS | Mono Chorus | RATE, DEPTH, MIX, INSTR (GTR / BASS) | — |
| FLANGE | Mono Flanger | RATE, DEPTH, RESO | — |
| PHASE | Script Phaser | SPEED, VOICE, INSTR (GTR / BASS) | MXR Phase 90 |
| WARM | Warm BBD Chorus | RATE, DEPTH, MIX, INSTR (GTR / BASS) | Boss CE-2 |
| DOUBLER | Guitar Doubler: a second guitar from the one you play, a copy 10 to 40 ms late whose timing, pitch (a few cents) and level drift at random like a second take; TIGHT from a tight double to a loose one, DETUNE how far the pitch may wander, MIX from dry to the double alone (constant power); in STEREO the dry guitar leans left and the double right (WIDTH), mono compatible; uses the modulation memory, so it cannot share a chain with a chorus, flanger or other modulation-memory effect; about 0.55 TAPE of DSP | TIGHT, DETUNE, MIX, WIDTH | TC Electronic Mimiq-style |
| SLICER | Pattern Slicer: a tremolo that opens and closes in a rhythm, one bar of sixteenth notes; RATE is beats a second (2 HZ = 120 BPM), so tap tempo and MIDI clock set it; DEPTH 100 = silence between the pulses, SHAPE from a hard chopper to a soft pulse; in STEREO, WIDTH sends each pulse to the other side, mono compatible | PATTERN (HALF / QUARTER / EIGHTH / 16THS / GALLOP / REV GAL / OFFBEAT / TRESILLO / CLAVE / SYNCO / TRANCE / STUTTER), RATE, DEPTH, SHAPE, WIDTH | — |
| AUTOPAN | Auto Panner: adapted from Airwindows AutoPan; the guitar swings between the speakers at RATE (tap tempo sets it), and with DRIFT each swing comes a little faster or slower so it never sounds mechanical; PHASE goes from a plain pan (0) through a circling swirl (50) to a tremolo (100); mono output hears only the level, so it needs OUTPUT MODE STEREO | RATE, DEPTH, PHASE, DRIFT | Airwindows AutoPan |
| PITCHDLY | Pitch Delay: adapted from Airwindows PitchDelay; an echo whose repeats come back pitch shifted, through a filter that sits in the repeats. PITCH 50 keeps the note, about 86 is an octave up, about 24 an octave down, and below about 14 the repeats play backwards. TIME 35 to 743 ms; REGEN can go past unity and growls instead of running away; FREQ and RESO set the filter in the repeats; MIX 50 is full dry plus full echo. Mono, uses the delay memory (one delay per chain; DIGI, TAPE, BBD or PING can share it with TIME up to about 258 ms). |
| ANTDLY | Ant Delay: a light slapback (TIME 40–150 ms, LEVEL, REPEAT, TONE) in the free end of the delay memory, so it fits after SHIMMER, FREEZE, REVERSE, LOFI, DUCKVERB or PITCHDLY; not with the delays, VERBITY2 or CLEARCOAT. Frost's own code. |
| GRAIN | Granular Delay: plays back small grains of what you played from about TIME ago (tap tempo), up to three at once, at 0.5x, 1x or 2x speed or a random octave, some reversed (REVERSE), scattered (SPRAY) and piled up (FEEDBACK). QUALITY ECO reaches about 1 s at half the cost, HQ 0.5 s; uses the delay memory | TIME, SIZE, DENSITY (1 / 2 / 3), PITCH (0.5X / 1X / 2X / RND OCT), REVERSE, SPRAY, FEEDBACK, QUALITY (ECO / HQ), MIX | Red Panda Particle, Chase Bliss Mood |
| LADY | Electric Lady Flange | RATE, RANGE, COLOR, MATRIX, INSTR (GTR / BASS) | Electro-Harmonix Electric Mistress |
| JET | Jet Flanger | MANUAL, WIDTH, SPEED, REGEN, INSTR (GTR / BASS) | MXR M117 Flanger |
| VIBE | Photocell Vibe | SPEED, INTENS, MODE, VOLUME, INSTR (GTR / BASS) | Shin-ei Uni-Vibe |
| WARBLE | Warble Vibrato | RATE, DEPTH, RISE, MODE, INSTR (GTR / BASS) | Boss VB-2 |
| TREM | Classic Tremolo | RATE, WAVE, DEPTH | Boss TR-2 |
| H-TREM | Harmonic Tremolo: lows and highs pulse in opposite phase | RATE, DEPTH, LEVEL | — |
| ROTARY | Rotary Speaker: SLOW/FAST rotors glide between speeds; BALANCE mixes drum and horn | SPEED, DEPTH, BALANCE, LEVEL, INSTR (GTR / BASS) | — |
| RING | Ring Modulator: FREQ is the carrier in Hz | FREQ, MIX | — |
| ENVWAH | Envelope Auto Wah | SENS, MANUAL, DECAY, MODE, VOWEL 1, VOWEL 2, RATE, MIX, INSTR (GTR / BASS) | Boss AW-3 |
| BASSWAH | Bass Envelope Filter: a resonant low-pass that opens with your attack, for funk and slap bass; SENS how far it opens, FREQ where it rests, RES the peak (it never self-oscillates), DECAY the envelope release, BLEND dry to filter | SENS, FREQ, RES, DECAY, BLEND | — |
| WAH | Classic Wah: a foot-controlled band-pass swept from about 350 Hz (heel) to 2.2 kHz (toe); with EXP ON it follows an expression pedal on MIDI CC 101 | PEDAL, Q, LEVEL, EXP, INSTR (GTR / BASS) | Dunlop Cry Baby |
| FOXY | Foxy Foot Phaser | SPEED, DEPTH, REGEN, STAGES, MANUAL, MODE, MIX, INSTR (GTR / BASS) | Foxx foot phaser |
| STUTTER | Kill Stutter (momentary, HOLD): a killswitch or rhythmic chopper while held | HOLD, RATE, DUTY, SLEW, MODE (STEADY / RAMP UP / RAMP DN), FOOT (BYPASS / LATCH / MOMENT) | — |
| TAPESTOP | Tape Stop (momentary, HOLD): tape or turntable brake and spin-up; uses the delay memory | HOLD, STOP, START, TONE, CURVE (VINYL / LINEAR), FOOT (BYPASS / LATCH / MOMENT) | — |
| GLITCH | Micro Loop Glitch (momentary, HOLD): loops the last 8-90 ms; uses a modulation memory | HOLD, SIZE, PITCH, SLIP, MIX, FOOT (BYPASS / LATCH / MOMENT) | — |
| RICOCHET | Pitch Dive (momentary, HOLD): glides the pitch away and back; uses a modulation memory | PITCH (-2 OCT / -1 OCT / -5TH / +1 OCT / +2 OCT), RISE, FALL, MIX, HOLD, FOOT | DigiTech Ricochet |
| FILTRAMP | Filter Ramp (momentary, HOLD): a filter sweep you hold | SWEEP, RES, SPEED, MODE (WAH / LOWPASS / HIGHPASS), HOLD, FOOT, INSTR (GTR / BASS) | — |
| FORMANT | Vowel Filter (momentary, HOLD): three resonant formant filters on a vowel scale (A 0, E 25, I 50, O 75, U 100); while held it glides from VOWEL to TARGET in GLIDE ms. MODE MORPH is always on, ENGAGE only while held, TOUCH follows the picking. SHIFT moves the formants ±12 semitones; LEVEL 50 is unity | VOWEL, TARGET, GLIDE, RES, HOLD, FOOT, SHIFT, MODE (MORPH / ENGAGE / TOUCH), MIX, LEVEL | — |
| STEPS | Step Filter: a resonant filter whose cutoff jumps in a pattern of sixteenth-note steps, in time with tap tempo or MIDI clock. FREQ is the cutoff of the lowest step and DEPTH how many octaves (up to 5) the highest step reaches; GLIDE slides between steps; RANDOM and RND LOOP make new patterns; BANDPASS has a fixed +4 dB make-up | STEPS (4 / 8 / 16), PATTERN (RAMP UP / RAMP DN / TRIANGLE / OCTAVES / PULSE / ARP / STAIRS / TECHNO / FUNK / GALLOP / RANDOM / RND LOOP), RATE, FREQ, DEPTH, RESO, GLIDE, TYPE (LOWPASS / BANDPASS), MIX | — |
| HAVOC | Feedback Havoc (momentary, HOLD): runaway-feedback noise wash; uses the delay memory | TIME, CHAOS, TONE, TAIL, HOLD, FOOT | — |
| ENSEMBLE | Chorus Ensemble: adapted from Airwindows ChorusEnsemble; four chorus voices at one to four times a base delay, swept a radian apart, for a thick string-machine chorus. SPEED 0.9 Hz at 50, 7 Hz at 100; DEPTH spreads the voices (base delay up to 400 samples, 9 ms); MIX 0 dry, 100 voices only. Uses a modulation memory | SPEED, DEPTH, MIX, INSTR (GTR / BASS) | Airwindows ChorusEnsemble |
| FLUTTER | Tape Flutter: adapted from Airwindows Flutter2; the wobble of a worn tape transport on its own, without echo or reverb. FLUTTER is the depth (up to 4 ms), SPEED the fastest rate, and each cycle picks a new random rate below it; MIX 0 dry, 100 wobble only. Uses a modulation memory | FLUTTER, SPEED, MIX, INSTR (GTR / BASS) | Airwindows Flutter2 |

## Dynamics / EQ

| Label | Sound / function | Controls | Inspired by |
|---|---|---|---|
| SQUASH | Squash Comp | OUTPUT, SENS, INSTR (GTR / BASS) | MXR M102 Dyna Comp |
| BLEND | Blend Comp; PICKUP BASS gives a slower attack, a longer release and a detector that ignores the lows under 100 Hz, for bass (no pumping on low notes) | SUSTAIN, LEVEL, BLEND, TONE, PICKUP (SINGLE / HUMBKR / BASS) | Keeley Compressor Plus |
| EQ-9 | 9-Band Graphic EQ; ±15 dB per band and output level | 62.5, 125, 250, 500, 1K, 2K, 4K, 8K, 16K, LEVEL | MXR-style octave band layout |
| BASSEQ | Bass Graphic EQ: seven bands for bass at the GEB-7's centres, ±15 dB each, and output level; the three close mids (400, 500, 800) are two thirds of an octave wide, the others one octave | 50, 120, 400, 500, 800, 4.5K, 10K, LEVEL | Boss GEB-7 |
| CALIEQ | Cali 5-Band EQ: broad bands for the classic "V" (80 and 6.6K up, 750 down); best after an amp | 80, 240, 750, 2.2K, 6.6K, LEVEL, INSTR (GTR / BASS) | Mesa/Boogie Mark IIC+ graphic EQ |
| NOISE | Noise Suppressor | THRESH, DECAY, MODE | Boss NS-2 |
| NOISEX | Adaptive Suppressor | THRESH, DECAY, DAMP, MODE | Boss NS-1X |
| MB-CMP | Three Band Compressor | LOW THR, MID THR, HI THR, RATIO, ATTACK, RELEASE, MIX, LEVEL | — |
| SWELL | Volume Swell: each note after a pause fades in over ATTACK ms; higher SENS swells quieter notes | ATTACK, SENS, LEVEL | — |
| OPTO | Optical Compressor: a smooth studio leveller with a soft attack and a release in two stages, quick at first and then slow; PEAK how much it squashes, GAIN the level after it, MIX blends the dry guitar back in, WARMTH a little tube colour | PEAK, GAIN, MIX, WARMTH, INSTR (GTR / BASS) | Teletronix LA-2A |
| DEESS | De-esser: tames harsh picked or sung "S" sounds in the 4-10 kHz band; over THRESH it cuts that band (SPLIT) or the whole signal (WIDE) by up to DEPTH, with a 1.5 ms attack and a 35 ms release; DEPTH 0 is transparent | FREQ, THRESH, DEPTH, MODE (SPLIT / WIDE) | - |
| EXCITER | Air Exciter: adds harmonics of the band over TUNE to the dry signal for air and presence; DRIVE pushes the harmonics, MIX blends dry against harmonics | TUNE, DRIVE, MIX, MODE (AIR / CRISP) | - |
| POINT | Pick Shaper: adapted from Airwindows Point; a transient shaper that brings the attack of the pick up or down without compressing. A fast and a slow follower of the level set the gain (fast over slow): POINT above 0 lets the attack jump out, below 0 holds it back and lifts the tail, 0 is flat. SPEED is how fast the fast follower reacts (past about 40 it follows the wave and adds grit); the gain is held to +18 dB. LEVEL 50 = unity. Mono, its own small state (no workspace) | POINT, SPEED, LEVEL | Airwindows Point |
| GATELOPE | Filter Gate: adapted from Airwindows Gatelope; a gate that closes by filtering instead of cutting. Above THRESH the band opens; below it the top rolls off and the bottom thins out until the band shuts. TREBLE and BASS set how long the top and the bottom hold, ATTACK how softly it opens (0 fastest), MIX blends the dry guitar back. THRESH is cubed (10 = -60 dB, 50 = -18 dB). Mono, its own small state (no workspace) | THRESH, TREBLE, BASS, ATTACK, MIX | Airwindows Gatelope |
| POWERSAG | Power Sag: adapted from Airwindows PowerSag2; a power supply running out of current, so loud playing sinks. RANGE sets the window (3 ms at 30, chewing the wave; 0.37 s at 100, a slow sag from a lower level); SAG mixes it (100 full, 0 dry, -100 only what the sag took away); LEVEL 50 = unity. Mono, its own small state (no workspace) | RANGE, SAG, LEVEL | Airwindows PowerSag2 |

## Utility / Cab

| Label | Sound / function | Controls | Inspired by |
|---|---|---|---|
| GATE | Noise Gate | THRESH | — |
| EQ | Three Band Eq | BASS, MID, TREBLE | — |
| IR | Cabinet Ir | VOL, LOW CUT, HIGH CUT | — |
| HLPF | High/Low Pass: HP FREQ (20 Hz = OFF) and LP FREQ (18 kHz = OFF), each with Q and 6/12 dB slope; merges the old HPF and LPF | HP FREQ, HP Q, LP FREQ, LP Q, HP SLOPE, LP SLOPE | — |
| ACOUST | Acoustic Simulator | BODY, TOP, MODE, MIX, LEVEL | Boss AC-3 |
| LINESEL | Line Selector: a switch for everything after it. ON the signal goes on to the next blocks; OFF it goes straight to the output and the blocks after it get silence, so delays and reverbs there ring out. FX LEVEL the level into the next blocks, OUT LEVEL the level straight to the output (100 = unity) | FX LEVEL, OUT LEVEL | Zoom MS-50G LineSel |
| RAINSEL | Rain Selector: a switch and a blend for everything before it. ON mixes the clean guitar (DRY) with what the blocks before it made (WET); OFF plays only the clean guitar. 100 = unity. The first one after a SPLIT is its join (pedal list RAIN / JOIN, chain tag A+B): DRY is path A, WET path B, both 100 when chosen there | DRY, WET | RainSel, the community's variation of the Zoom LineSel |
| SPLIT | Two Amp Split: two chains in parallel. The blocks before it are path A; the blocks after it start again from the clean guitar and are path B. Both are summed at the output, or at a RAINSEL placed after path B. OFF plays path A alone. 100 = unity; in STEREO, WIDTH 100 puts A on the left and B on the right | AMP A, AMP B, WIDTH | — |

## Amp / Capture

| Label | Sound / function | Controls | Inspired by |
|---|---|---|---|
| NAM | NAM A2 Lite: plays a capture and a cab after it | MODEL, CAB, GAIN, LEVEL, BASS, MIDDLE, TREBLE; with a cab: CAB VOL, LOW CUT, HIGH CUT | — |
| US-DLX | US Deluxe Clean | GAIN, BASS, MID, TREBLE, BRIGHT, MASTER, LEVEL | Fender '65 Deluxe Reverb |
| US-DBL | US Double Clean | GAIN, BASS, MID, TREBLE, BRIGHT, MASTER, LEVEL | Fender Twin Reverb |
| CHIME | Brit Chime 30: CUT progressively darkens the upper range | GAIN, BASS, MID, TREBLE, CUT, MASTER, LEVEL | Vox AC30 Top Boost |
| JAZZ | Jazz Clean 120 | GAIN, BASS, MID, TREBLE, BRIGHT, MASTER, LEVEL | Roland JC-120 |
| UK-800 | Brit 800 Crunch | GAIN, BASS, MID, TREBLE, PRESENCE, MASTER, LEVEL | Marshall JCM800 |
| CALI | Cali High Gain | GAIN, BASS, MID, TREBLE, PRESENCE, MASTER, LEVEL | Mesa/Boogie Dual Rectifier |
| BROWN | Brown Sound High Gain | GAIN, BASS, MID, TREBLE, PRESENCE, MASTER, LEVEL | EVH 5150 |
| SL-100 | Super Lead 100: three channels (MODE: CLEAN, CLEAN BRT, CRUNCH, CRUNCH BRT, LEAD; BRT = bright cap) | MODE, GAIN, BASS, MID, TREBLE, PRESENCE, MASTER, LEVEL | Soldano SLO-100 |
| BASSAMP | Bass Preamp: a bass DI preamp with a clean blend and an asymmetric soft drive that keeps the lows tight; BLEND goes from the clean DI (0) to the preamp (100), BASS / MID / TREBLE are the 3-band EQ (50 = flat) and LEVEL is the output (50 = unity) | DRIVE, BLEND, BASS, MID, TREBLE, LEVEL | — |

The amp heads are amps only: add an IR block after them for the cabinet. NAM
plays the original A2 capture chosen by MODEL; captures and cabinets are
added on the website. With single-coil pickups, see [Single coils and humbuckers](User%20Guide.md#single-coils-and-humbuckers).

UK-800, CALI and BROWN use additional downsampling rejection and
antiderivative anti-aliasing in their clipping stages to reduce digital
fold-back at high gain; they cost more DSP than the clean heads. The clean
heads retain their existing downsampling filter. Amp models remain compact
approximations, and high-gain aliasing is reduced rather than eliminated.

SL-100 preserves very quiet signals through its clipping stages.

## Pitch

| Label | Sound / function | Controls | Inspired by |
|---|---|---|---|
| OCTAVE | Polyphonic Octaver | DRY, SUB OCT, OCT UP | Electro-Harmonix POG |
| DROP | Drop Tune | DROP, MIX | — |
| BASS | Bass Simulator: a bass line from the guitar, one octave down, as analog octave dividers do it; SUB is the octave below, DRY the guitar, TONE rounds it. Single notes only | SUB, DRY, TONE, LEVEL | Boss OC-2 style octave divider |
| SUBOCT | Analog Sub Octave: one and two octaves down from a flip-flop divider, like the analog pedals; DIRECT is the clean bass, OCT 1 and OCT 2 the two sub levels, TONE from a round sub (0) to a square one (100). Single notes only | DIRECT, OCT 1, OCT 2, TONE | — |
| NASTY | Nasty Pitch: adapted from Airwindows PitchNasty; a pitch shifter that sounds like an old sampler, with the loop's seam left in. INTERVAL -12 to +12 semitones, BEND a smooth extra +/-12 (for an expression pedal: a whammy), GRIND the loop (0 smoother and echoey, 100 a buzz), FEEDBACK shifts each pass again, MIX 0 dry / 100 shifted, LEVEL 50 unity. Single notes track best. Uses a modulation memory | INTERVAL, BEND, GRIND, FEEDBACK, MIX, LEVEL | Airwindows PitchNasty |
| SYNTH | Mono Synth: a guitar synth. The note you play drives an oscillator (SQR follows the string exactly; SAW and PULSE have smoothed edges; SINE and TRI are soft and round) through a resonant low-pass that your picking opens; OCTAVE −2 to +1, GLIDE between notes; single notes | WAVE (SQR / SAW / PULSE / SINE / TRI), OCTAVE (-2 / -1 / 0 / +1), CUTOFF, RESO, ENV, DECAY, GLIDE, MIX, LEVEL | Electro-Harmonix Micro Synthesizer, Boss SY-1 |
| WHAMMY | Pedal Pitch: pitch shift set by a pedal; from the heel (no shift) to the toe it reaches INTERVAL, up to two octaves up or down (DIVE). With EXP ON an expression pedal (MIDI CC 102, as WAH) moves it; DETUNE raises by up to 25 cents for doubling; uses a modulation memory | INTERVAL (OCT DN / 5TH DN / 4TH UP / 5TH UP / OCT UP / 2OCT UP / DIVE), PEDAL, EXP, MODE (WHAMMY / DETUNE), MIX, LEVEL | DigiTech Whammy |
| HARMNY | Harmonizer: follows the single notes you play (SYNTH's two-detector tracker) and adds a second voice that stays in KEY and SCALE: a third, fifth or sixth above, an octave up, a third below or an octave down; a note outside the scale takes the interval of the scale note below it; uses a modulation memory | KEY (C .. B), SCALE (MAJ / MIN / DORIAN / MIXO / PENTA), VOICE (3RD UP / 5TH UP / 6TH UP / OCT UP / 3RD DN / OCT DN), TRACK, MIX, LEVEL | Boss HR-2, DigiTech Harmony Man |

## Common controls

BLUESY, HORSE, BREAK, MOUSE and PLUS use block processing to reduce repeated
control calculations while retaining their filters and antialiased clipping.
Their controls and preset format are unchanged. Drive model changes clear
cached coefficients before processing the new model.

| Control | How to use it |
|---|---|
| GAIN / DRIVE | Increase input drive/distortion; recheck output loudness afterwards |
| VOL / LEVEL / MASTER | Balance loudness; amp MASTER can also change the response |
| MIX / E.LEVEL | Blend the effect or set its wet contribution |
| TONE / TOP / BASS / TREBLE | Adjust the tonal balance |
| TIME | Space between repeats; milliseconds where marked MS |
| F.BACK / FEEDBACK | Number/strength of repeats; start low |
| RATE / SPEED | Modulation speed; frequency where marked HZ |
| DEPTH | Amount of modulation |
| THRESH / SENS | Gate/filter sensitivity; raise carefully so quiet playing remains audible |

## Effect-specific tips

- **DIGI:** FOOT=BYPASS uses the normal selected-block bypass. FOOT=HOLD
  makes the selected footswitch hold/release the delay's hold function.
- **WARBLE:** MODE=UNLATCH is momentary: the selected effect stays enabled
  while the footswitch is held. Other modes use their normal behavior.
- **ACOUST:** choose STANDARD, JUMBO, PIEZO or ENHANCE, then adjust BODY,
  TOP and MIX. For a starting acoustic-like sound, bypass electric amp/cab
  blocks and add only a little compression and reverb.
- **LINESEL:** place it before the blocks you want to switch together and
  use its footswitch or a CTL group: one press takes the rest of the chain in
  or out. It also skips an amp or cabinet placed after it, so for a delay and
  reverb send put it after the cab. It does not save DSP: the blocks after it
  keep running so their tails can ring out. With OUTPUT MODE STEREO, put
  stereo effects after it; one before it plays in mono.
- **SPLIT:** for two amps at once, use amp A, cab A, SPLIT, amp B, cab B. Path B
  starts where the chain begins, so a drive or gate before amp A is not heard in
  amp B: add another one after SPLIT if you want it there too. To share a cab,
  delay or reverb, put a RAINSEL after amp B and the shared blocks after it (DRY
  is then path A and WET path B; chosen there on the pedal or in the website both
  start at 100, which keeps SPLIT's levels; the chain shows it as A+B). Without
  a RAINSEL, a delay or reverb after amp B plays on path B only. Both amps always
  use DSP, also while SPLIT is off.
- **RAINSEL:** place it after the blocks you want to switch or blend together.
  ON is a parallel mix of the clean guitar and those blocks, for example for a
  clean blend with a fuzz on bass. The clean guitar is the sound where the chain
  begins, so OFF also skips an amp or cabinet placed before it: for an effects
  blend, put the amp and cab after it. It does not save DSP, and stereo effects
  before it keep their width.
- **DROP:** choose the tuning shift and mix. Each pick attack plays about
  1.5 ms after you hit the string; held notes then lag by up to about one
  period of the lowest note (up to about 25 ms for a low chord). Very dense or
  out-of-tune chords can still waver slightly; check it with your own playing
  before performance.
- **OCTAVE:** the octave model is experimental. Single notes and simple chords
  track cleanly; wide six-string chords, especially an octave up, still sound
  smeared. Treat it as experimental behavior rather than an exact reproduction of a
  commercial pedal.
- **Gates/suppressors:** start with a low threshold and raise it until idle
  noise is controlled, then verify soft notes and sustained notes are retained.
- **IR and amp blocks:** an amp head and a cabinet are separate. Match output
  levels with the cabinet active for direct/headphone listening.

More: [User Guide](User%20Guide.md) · [Website Guide](Website%20Guide.md) ·
[MIDI commands](MIDI%20Command.md)
