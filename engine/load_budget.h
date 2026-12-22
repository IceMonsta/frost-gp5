#ifndef FROST_LOAD_BUDGET_H
#define FROST_LOAD_BUDGET_H
/* 32i DSP load admission. A route or preset is refused (FROST_SLOT_DSP_LIMIT,
 * "DSP LIMIT" on the pedal) when its estimated DSP cycles per 64-sample block
 * exceed FROST_LOAD_BUDGET_CYCLES. The block deadline is 278,494 cycles (100%
 * on the DSP meter); the budget keeps room for the work outside the effects
 * (~30-40k: audio I/O, IR link, line stage), knob-edit commands and route fades.
 *
 * Estimate = FROST_LOAD_BASE_CYCLES + sum of the per-type costs of every
 * non-empty slot (bypassed slots included: they can be switched on later).
 * Costs are the slot-load meter maxima measured on the pedal, each type alone
 * with default settings, rounded up to 100 cycles: the larger of the silent
 * sweep (2026-11-23, build 32h) and a sweep WHILE PLAYING (2026-11-24, build
 * 32v; reverbs and delays cost more with a signal). SPACE is costed per MODE
 * (frost_load_rv6_mode): a preset uses its stored mode, a route change the
 * slot's current mode, and a MODE edit is refused when the new mode would not
 * fit (frost_slots_apply). Checked against the pedal while playing:
 *   SCREAM UK-800 IR DIGI SPACE(mode 2)  274,100  measured 272-278k, late blocks (refused now)
 *   BOOST  UK-800 IR DIGI SPACE(mode 2)  248,000  (factory Singing Lead since beta.10)
 * UK-800/CALI/BROWN re-measured silent after the tightening (2026-11-24,
 * candidate amp1): 81,674 each; their cost does not depend on the signal.
 * Re-measure when an effect's cost changes
 * (each effect alone on the pedal with the slot-load meter, while playing). */
#include "engine/metadata.h"
#include "engine/hot_code.h"
/* Tables and estimator keep their original dsp-data flash placement. Overlay
 * firmware copies the tables to RAM at boot for route/preset admission; DSP
 * code flash has no room.
 * Include from exactly one translation unit (firmware/protocol/slots.c). */
#ifndef FROST_NATIVE_48K
/* Base: whole-block cost with every slot empty. 9-slot step 5 (2026-11-30):
 * measured 18,583 max / 15,473 mean on the pedal (load meter, idle, no
 * commands); was an estimate of 20,000. */
/* 2026-12-21: the per-type costs are now each type alone (slot-load meter), so the base carries the
 * whole block outside them: every slot empty, the load meter's settled total is 45,578 silent and 45,577
 * playing (process 19,683 / 19,030; the rest is audio I/O, the IR link and the line stage), +2%. The
 * periodic ~63k windows (about one in five, empty chain too) are not covered, as before. Check: the
 * 2026-12-01 NAM chain (GATE BOOST TS EQ NAM IR CHORUS DIGI SPACE HALL; quiet totals 254.7k ENHANCED,
 * 218.8k STANDARD) is estimated 245.6k / 210.6k, 9.1k / 8.2k under (the old table: 9.7k / 11.2k). */
/* 2026-12-21 chain check: the empty block on this build settles at 46,882 (45,578 on the ring build), +2%. */
#define FROST_LOAD_BASE_CYCLES 47900u
/* Nine slots (2026-12-01): 250,000 admitted chains that broke the controller IR link on every
 * edit and even idle. Pedal sweep of nine-block IR chains with single edits (A7b, silent): quiet
 * block total <= ~245k stays clean, ~256k breaks; total ~= estimate + 32..40k. 220,000 keeps every
 * factory preset loadable (highest: AMBIENT BLOOM 218,100, NASHVILLE SNAP 218,000; both measured
 * clean, totals 236k/228k) and refuses the 256k sweep chain (220,300 with WARM corrected). */
/* 2026-12-02: 230,000. After the 9-slot speed work the table tracks the measured quiet total
 * within ~5k (variant sweep of the live chain GATE BOOST drive EQ NAM-LITE IR mod delay reverb,
 * 27 chains, no late blocks, 0/12 IR-link breaks up to 245k), no longer estimate + 32..40k.
 * 230,000 keeps >= ~12k under the ~245k edit-safe total for playing. */
#define FROST_LOAD_BUDGET_DEFAULT 230000u
#ifndef FROST_LOAD_BUDGET_CYCLES
#define FROST_LOAD_BUDGET_CYCLES FROST_LOAD_BUDGET_DEFAULT
#endif
static const uint32_t frost_load_cost[FROST_EFFECTS] FROST_XDATA={
     /* 2026-12-21 chain check (draft image on the pedal, silent): CHORUS, WARM, SHIMMER, REVERSE, DUCKVERB,
      * ENSEMBLE and BASSEQ re-measured alone on this build (they changed after the ring build, or were not in
      * it); UK-800 and SL-100 came out 1.2-1.4k above their ring values. Nine near-limit chains settled
      * 18-35k under their estimates, 0 late blocks, edits included. */
     /* 2026-12-21 pedal sweeps (ring build 8dbd1a2, FROST_FW 0.3.0, slot-load meter):
      * every type alone in slot 1, defaults, ON, every mode of the mode-costed types, silent and playing;
      * cost = the larger of the settled slot-load max and the block total over the empty block (both passes)
      * +2%, rounded up. Raised where the old charge was
      * lower; lowered unless the old charge covers a documented worst setting or transient, or the code
      * changed after the measured build (CHORUS, WARM, SHIMMER, REVERSE, DUCKVERB); BASSEQ not measured.
      * Values in the per-type comments below are the earlier measurements. */
     /* 14 DS-1, 57 BOOST: 9-slot step 5 (2026-12-01), silent, alone in slot 1:
      * BOOST 8,845 -> 7,845 (old value scaled); DS-1 41,365 after (no same-pedal
      * before value; silent max +2%, above its old 40,400). */
     /* 9, 10, 11, 13, 15, 16, 31, 32: 9-slot step 4 (2026-11-30): old value x
      * after/before silent slot-load maxima on the same pedal: TS 33,112 ->
      * 33,100, BD-2 40,655 -> 41,158, KLON 36,241 -> 37,535 (code unchanged:
      * overlay placement), OCD 56,104 -> 51,280, RAT 43,153 -> 36,789, DIST+
      * 39,656 -> 33,770, GE-9 38,134 -> 33,888, NS-2 34,574 -> 16,777. */
     /* 0 GAIN (merged with BOOST) and 37 HLPF (merged HPF + LPF): NOT pedal-measured. ARM emulator
      * (tools/block_arm_bench.py, 2026-12-14), instructions a block against TAPE's 9,277 = 28,200 cycles in the
      * same run: GAIN with BRIGHT 1,937 = 5,888 cycles; HLPF with both filters at 12 dB 6,061 = 18,424 (one at
      * 6 dB 2,787). Rounded up. The old blocks measured 3,700 + 7,900 and 12,800 + 12,100 on the pedal.
      * GAIN on the pedal (2026-12-16, beta.13, slot-load meter, alone in slot 1, silent): 20,044, BRIGHT on
      * 20,625, so 21,100 (silent max +2%); the emulator's 5,900 was 3.6x low. */
     /* 2026-12-22 pedal (main, image 4b315b37, alone in slot 1, silent, settled windows after start-up, max +2%):
      * GAIN 0 (settled as one block): 8,166 with BRIGHT, 7,334 cut, so 8,400 (the default setting alone: 7,100);
      * EQ-9 31, all bands +15 dB: 34,299 in its slot; the block total over the empty chain gave 36,500, kept. */
     8400,  7500,  6300, 12400, 10400, 22500,   /*  0.. 5 */
     /* 6 CHORUS, 9 TS, 17 DIGI: block entries (B4, 2026-12-01). Pedal, no-limit test image, quiet
      * block total with the block removed from GATE BOOST TS EQ IR CHORUS DIGI SPACE (base 183.5k,
      * two runs): TS 22,200 (was 33,300), CHORUS 17,000 (22,600), DIGI 20,000 (35,400); +100. */
     /* 8 REVERB: pedal 2026-12-17 (alone in slot 1, silent, DECAY/TONE/MIX 100): HQ 113,715 (the table's value),
      * STD 78,667 after the start-up windows; silent max +2% (frost_load_reverb_quality). */
     14800, 20300, 116000, 25700, 33700, 34100,   /*  6..11 */
     /* 17 DIGI, 19 SPACE (HALL), 42 TAPE, 60 PING: half-rate echo/reverb paths (B1/B2, 2026-12-01),
      * pedal quiet block total with the block removed from the target chain (GATE BOOST TS EQ IR
      * CHORUS DIGI SPACE, no-limit test image): DIGI 35,400 (was costed 32,000, 9k under before
      * B2), SPACE HALL 42,300 (55,800 before B1), TAPE 32,200 and PING 28,300 swapped in for DIGI. */
     /* 8 REVERB: 2026-12-09 Hadamard FDN kernel (tools/reverb_arm_bench.py,
      * Unicorn Cortex-M4 emulator, settled 64-sample blocks): 22,605 -> 37,732
      * instructions/block max, 1.669x the previous Schroeder block loops.
      * NOT yet measured on the pedal: the old entry 66,900 scaled by that
      * ratio, rounded up. Re-measure while playing before release. */
     /* 9-slot round 2 (2026-12-02): block entries, and the line/USB output in LARGE. Pedal,
      * no-limit test image, quiet totals with one block swapped into GATE BOOST TS EQ NAM-LITE IR
      * CHORUS DIGI SPACE (199.7k): cost = swapped-out block + difference, +100. OBSESS 38,800,
      * BBD 43,900, EQ-9 28,600, TAPE 28,200, MEGA 37,700, SAW 32,200, BLAST 43,900. DS-1
      * (unchanged) came out at 40.4k against its 42,200: the method agrees. */
     /* 12 BREAK and 15 RAT with their MODE / CLIP switch (2026-12-14): NOT pedal-measured. ARM emulator, instructions
      * a block at most: BREAK 8,611 -> 8,698 in OD, its 27,300 scaled and rounded up; RAT 10,289 ->
      * 10,122, unchanged. BREAK in DIST takes 10,109 (about 32,100 cycles): the 4,500 more are NOT counted, so
      * that a chain that played with the old BREAK still loads; they come out of the 12k the budget keeps free.
      * BREAK on the pedal (2026-12-16, beta.13, slot-load meter, alone in slot 1, silent): OD 22,159, BOOST
      * 22,160, DIST 29,027; one value for all MODEs, so DIST's 29,700 (silent max +2%). */
     24200, 43400, 40800, 28800, 32100, 15000,   /* 12..17 */
     /* 22 WARM: 24,000 -> 29,000 (2026-12-01): in the nine-block IR sweep, WARM in place of TREM
      * (18,300) raised the quiet block total by 10.5k, not 5.7k. */
     /* 18 BBD, 20 SPRING, 25 VIBE, 43 FACE, 44 ACOUST, 56 BIG PI (2026-12-12): block entries with the knob
      * values once a block; BBD's echo path and SPRING's tank at 22,050 Hz. NOT yet measured on the pedal:
      * ARM emulator (tools/block_arm_bench.py), block maxima before -> after in instructions: BBD
      * 13,891 -> 5,982, SPRING 22,849 -> 13,968, VIBE 12,624 -> 6,081, FACE 15,330 -> 11,599, ACOUST
      * 14,864 -> 9,159, BIG PI 13,011 -> 10,128 (TAPE 9,276 = 28,200 cycles in the same run). Each is the
      * larger of its old pedal value (43,900 68,700 41,900 42,200 45,800 36,100) scaled by that ratio and
      * TAPE's scaled by instructions, rounded up. Re-measure while playing before release. */
     16700, 30600, 32700, 12600, 24800, 18100,   /* 18..23 */
     /* 28 OCTAVE, 34 DROP: beta.15 splicing shifters (effects/common/pitch_shift.h).
      * NOT yet measured on the pedal: the old pedal maxima (110,700 / 33,500)
      * scaled by the new/old Cortex-M4 emulator block maxima
      * (tools/pitch_arm_bench.py: 54,924/41,495 and 25,497/14,350, plus
      * ~1,300 slot overhead each): 145,500 / 57,400. 2026-12-11: same output bit for
      * bit, cheaper search and one call a block; block maxima 55,535 -> 44,846 and
      * 25,497 -> 20,456, so 119,400 / 46,600, rounded up. Re-measure while playing. */
     /* 2026-12-17 pedal (alone in slot 1, silent, DRY/SUB/UP 100; DROP 3 STEP, MIX 100): OCTAVE 108,213,
      * DROP 52,623 after the start-up windows; silent max +2%. */
     16800, 18300, 25900, 7200,112400, 12500,   /* 24..29 */
     /* EQ-9 conservative estimate for nine bands and output gain; remeasure on pedal. */
     24000, 36500, 19900, 79900, 53500, 29500,   /* 30..35 */
     24700, 10700, 6500, 21400, 19200, 30100,   /* 36..41 */
     /* 45..51 amp heads and 33 NAM FCM: 9-slot AMP kernels (2026-11-30, branch
      * nine-slot-amp), pedal slot-load meter, alone in slot 1, defaults, ON,
      * before -> after on the same pedal: UK-800 81,680 -> 56,325, CALI/BROWN
      * 81,802 -> 56,441 (56,441 at GAIN 100; signal-independent, costed at the
      * maximum), US-DLX 51,545 -> 37,548, JAZZ 51,581 -> 35,575, NAM 84,735 ->
      * 74,492. US-DLX, JAZZ and NAM: the old table value scaled by after/before,
      * rounded up; US-DBL 35,575 and CHIME 35,569 (after only): +6%.
      * 2026-12-08 lead ADAA (UK-800/CALI/BROWN, amp-lead-adaa): pedal load meter, alone in
      * slot 1, silent (silence is the costliest case in the emulator), two windows each: the
      * head adds 73,026 (all three; was 56,441, emulator +28-32%), costed at 73,100. Same run:
      * US-DLX adds 35,416 and JAZZ 32,755 (their loop got cheaper); their entries stay. */
     /* 42 TAPE: 46,500 (2026-12-02): in the variant sweep TAPE in place of DIGI measured 233.1k
      * against an estimate of 218.8k (the B2 swap value was 14.3k low). Block entry: 28,200 (see 13). */
     33000, 29200, 26600, 32800, 34100, 32800,   /* 42..47 */
     32800, 70000, 70200, 70000,   /* 48..51 */
     /* 52..58 ROTARY RING CRUSH H-TREM MUFF BOOST SWELL */
     18600, 7000,  10200, 9900, 29800,  4600, 6300,
     /* 59 CALI EQ: slot-load meter max 29,608 on the pedal (2026-11-25,
      * beta.14 check build, alone in slot 1, defaults, ON; signal-independent). */
     23400,
     /* 60 PING: pedal 2026-11-25 (stereo build), silent, alone, ON: slot 35,503
      * in STEREO (29,877 in MONO) plus ~2,100 for the stereo output stage; with
      * the ~7% delays add while playing (DIGI 30.1k silent / 32.0k playing).
      * Half rate (B2): 28,300 in the target chain (see 17). */
     24300,
     /* 61 SL-100: pedal 2026-11-25 with the settled block kernel, alone, ON,
      * silent (amp cost does not depend on the signal): LEAD 80,959 (the
      * default and the costliest), CRUNCH 67,399 (BRT 68,485), CLEAN 53,305
      * (BRT 54,398). Costed at LEAD. (Per-sample kernel was LEAD 102,021.) */
     56200,
     /* 62..65 YELLOW MEGA SAW BLAST (effects/drives2): pedal 2026-11-30
      * (build 0.1.0-dev.drives2), alone in slot 1, defaults, ON, silent: slot-load
      * meter max YELLOW 30,863, MEGA 44,917, SAW 42,916 (42,894 at LOW/HIGH
      * 100), BLAST I 46,896, BOOST 30,787, II 49,532 (costed at II). Same run:
      * MOUSE 43,134, OBSESS 56,100, SCREAM 33,098, ORANGE 39,850, each within
      * 1.5% under its table value (which includes playing), so costed at the
      * silent maximum +2%, rounded up. Not yet re-measured while playing. */
     24200, 37300, 36000, 42300,
     /* 66 BASS (effects/bass): pedal 2026-11-30 (main 396258e + #21), alone in
      * slot 1, defaults, ON, silent: slot-load meter max 24,712 (24,713 in
      * BASS YELLOW UK-800 IR). Costed at silent max +2%, rounded up, like the
      * drives; the 18,000 estimate was low. */
     30000,
     /* 67 WAH (effects/wah): pedal 2026-12-02 (stage-w1), alone in slot 1, load meter process
      * max 33,625 against 20,769 empty: 12,856 (same with EXP ON, and +100 while CC 11 sweeps at
      * 100 messages a second). Costed +2%, rounded up. */
     10900,
     /* 68 SHIMMER (effects/shimmer): plate shimmer reverb, block entry on the delay ring (tank at quarter rate), like
      * TAPE. Not yet measured on the pedal. ARM emulator (tools/shimmer_arm_bench.py, 2026-12-08, octave
      * at half rate; 2026-12-08 smoother voicing: input anti-alias, octave diffusers): block maximum
      * 9,865 instructions in MONO against TAPE's 8,266 (1.193), 12,262 in STEREO (1.48). QUALITY
      * (2026-12-08): STD is the table value, HQ costs frost_load_shimmer_quality[1]; the runtime
      * switch costs STD 10,791 instructions (1.305, 36,900). 2026-12-08 less metallic (image filter on the
      * tank output, parabolic LFOs, long HQ grains): STD 11,314 (1.369, 38,600). 2026-12-09 denser: STD
      * 12,225 (1.479, 41,800). Until the slot-load meter says otherwise. */
     34400,
     /* 69 TAPESAT (effects/tape_sat): its own state, no delay ring. Block entry, record pre-emphasis,
      * saturation (ADAA1), treble lift, de-emphasis, 85 Hz TPT head bump, gap-loss one-pole, DC block.
      * NOT yet measured on the pedal: emulator block maximum 7,835 instructions against TAPE's
      * 8,256 (0.95x), scaled from TAPE's 28,200. */
     22200,
     /* 70 FREEZE (effects/freeze): ARM emulator (2026-12-09) block maximum 18,264 instructions
      * (STEREO crossfade) against TAPE's 8,266 = 28,200 cycles. Not yet measured on the pedal: the
      * upstream pedal measurement (beta.5, 19,909 with HOLD on, costed 20,400) is of the earlier
      * FREEZE, before the random grains, cloud, stereo and STACK. */
     /* FREEZE pedal 2026-12-17 (HOLD on, STACK on, every level 100, silent): 44,452 after the start-up
      * windows (about 118k for the first second after the type change); silent max +2%. */
     45400,
     /* 71 REVERSE (effects/reverse): delay workspace ring, no feedback. By QUALITY see
      * frost_load_reverse_quality (STD 17,500, HQ 32,700); this default (QUALITY unknown) is HQ's.
      * Not yet measured on the pedal. */
     17300,
     /* 72 LOFI (effects/lofi): delay workspace ring, four-line FDN at quarter rate. ARM emulator
      * (tools/shimmer_arm_bench.py, 2026-12-10), STEREO block maximum (as SHIMMER's) against
      * TAPE's 8,266 = 28,200 cycles: QUALITY STD (the default, the table's value) 8,087 = 27,600;
      * HQ 8,855 = 30,300 (frost_load_lofi_quality). Before QUALITY: 9,530 = 32,600.
      * Not yet measured on the pedal. */
     22200,
     /* 73 VERBITY2 (effects/verbity2): Airwindows Verbity2 port, five serial
      * 5x5 Householder groups at half rate on the delay ring. By QUALITY see
      * frost_load_verbity2_quality (0 = HQ 22,050 Hz core, the table's value;
      * 1 = STD 11,025 Hz core). NOT yet measured on the pedal: ARM emulator
      * (tools/verbity2_arm_bench.py, 2026-12-11, normalized matrix) block
      * maximum HQ 19,834 instructions in STEREO (mono 18,958; 31,265 before the
      * line rework of the same day, same output bit for bit) against TAPE's 8,317,
      * so 28,200 x 19,834 / 8,317 = 67,250, rounded up. Replace with the
      * slot-load meter while playing. */
     /* VERBITY2 pedal 2026-12-17 (SIZE/DECAY/TONE/MIX 100, TAIL on, silent): HQ 47,401, STD 22,037; silent
      * max +2% (frost_load_verbity2_quality). */
     61500,
     /* 74 DUCKVERB (effects/duckverb): delay workspace ring, four-line FDN at 22,050 Hz (REVERB STD's
      * topology) with the ducking follower. NOT pedal-measured: ARM emulator (tools/shimmer_arm_bench.py,
      * 2026-12-11) STEREO block maximum 9,313 instructions (mono 8,200) against TAPE's 8,321 in the same
      * run: 28,200 x 9,313 / 8,321 = 31,561, rounded up. Replace with the slot-load meter while playing. */
     24300,
     /* 75 CLEARCOAT (effects/clearcoat): Airwindows ClearCoat port, sixteen lines in four
      * 4x4 Householder groups on the delay ring. By QUALITY see frost_load_clearcoat_quality
      * (1 = HQ 44,100 Hz core, the table's value; 0 = STD 22,050 Hz). NOT pedal-measured: ARM
      * emulator (tools/shimmer_arm_bench.py, 2026-12-11) STEREO block maximum HQ 22,455
      * instructions (mono 21,805) against TAPE's 8,321: 28,200 x 22,455 / 8,321
      * = 76,101, rounded up. Replace with the slot-load meter while playing. */
     /* CLEARCOAT pedal 2026-12-17 (1541 HALL, MIX 100, TAIL on, silent): HQ 49,935, STD 31,457; silent
      * max +2% (frost_load_clearcoat_quality). 2026-12-22 (silent, SELECT 16): HQ 51,230, under the 52,400 kept. */
     52400,
     /* 76 CLIPPER (effects/clipper): three ADAA1 clippers, no workspace. NOT pedal-measured:
      * ARM emulator (tools/shimmer_arm_bench.py, 2026-12-11) block maximum TANH 6,642 (its
      * log2 slow path on big jumps), CLIP 3,633, HEAVY 4,797 against TAPE's 8,322 in the same
      * run: 28,200 x 6,642 / 8,322 = 22,507, rounded up. */
     20000,
     /* 77 DOUBLER (effects/doubler): one drifting copy on the modulation ring. NOT pedal-measured:
      * ARM emulator (tools/shimmer_arm_bench.py, 2026-12-11) block maximum 4,158 mono, 4,612
      * STEREO against TAPE's 8,321 in the same run: 28,200 x 4,612 / 8,321 = 15,630, rounded up. */
     17500,
     /* 78 LINESEL (effects/linesel): NOT pedal-measured. Counted in the firmware's disassembly (2026-12-12),
      * the output stage's add included: about 1,450 instructions a block while OFF, 3,300 while the switch or a
      * knob moves, against TAPE's 8,321: 28,200 x 3,300 / 8,321 = 11,184, rounded up. The blocks after it keep
      * running while it is OFF, so it saves no DSP. */
     11200,
     /* 79 RAINSEL (effects/rainsel): NOT pedal-measured. Counted in the firmware's disassembly (2026-12-12): about
      * 1,300 instructions a block, 3,100 while the switch or a knob moves, against TAPE's 8,321:
      * 28,200 x 3,100 / 8,321 = 10,506, rounded up. Like LINESEL, it saves no DSP. */
     10600,
     /* 80 DUALECHO (effects/dualecho): NOT pedal-measured. ARM emulator (tools/shimmer_arm_bench.py,
      * 2026-12-12): STEREO block maximum HQ 6,774 instructions against TAPE's 8,321 in the same run:
      * 28,200 x 6,774 / 8,321 = 22,957, rounded up (by QUALITY: frost_load_dualecho_quality). */
     26900,
     /* 81 OCTAVIA, 82 SLICER, 83 OPTO: no workspace, NOT pedal-measured. ARM emulator (tools/shimmer_arm_bench.py,
      * 2026-12-12), block maximum against TAPE's 8,323 = 28,200 cycles in the same run, rounded up:
      * OCTAVIA 4,266 = 14,454; SLICER STEREO 1,668 (mono 1,278) = 5,652; OPTO with WARMTH 3,761 (without
      * 2,357) = 12,743. SLICER on the pedal (2026-12-16, beta.13, slot-load meter, alone in slot 1, silent,
      * defaults): 6,610, so 6,800 (silent max +2%). */
     18100,
     6100,
     12200,
     /* 84 SPLIT (effects/split): NOT pedal-measured. The linked firmware in the ARM emulator (2026-12-12), everything
      * moving, the output stage's join with a stereo side included: 3,584 instructions a block against TAPE's 8,323:
      * 28,200 x 3,584 / 8,323 = 12,144, rounded up. With a RAINSEL as the join the pair runs less than both entries.
      * On the pedal (2026-12-16, beta.13, slot-load meter, alone in slot 1, silent, defaults): 18,130, so 18,500
      * (silent max +2%). */
     29800,
     /* 85 BASSAMP, 86 SUBOCT, 87 BASSWAH: no workspace, NOT pedal-measured. ARM emulator (tools/shimmer_arm_bench.py,
      * 2026-12-14), block maximum against TAPE's 8,323 = 28,200 cycles in the same run, rounded up:
      * BASSAMP with the EQ on and a tone knob turning 11,143 (EQ flat 9,230; the maximum is the clipper's
      * log2 path on the attack bursts, the mean 6,700..8,800) = 37,755; SUBOCT 3,508 = 11,886;
      * BASSWAH 1,674 = 5,672. BASSWAH on the pedal (2026-12-16, beta.13, slot-load meter, alone in slot 1,
      * silent, defaults): 6,541, so 6,700 (silent max +2%). */
     37800,
     13100,
     6700,
     /* 88 CLEARDRV, 89 DEESS, 90 EXCITER: NOT pedal-measured. ARM emulator (tools/block_arm_bench.py, 2026-12-14),
      * instructions a block at most: 7,484 (RAY), 3,291 and 7,338, at RAT's 36,789 measured cycles for 10,289
      * (TAPE's ratio gives 15 % less). Rounded up. */
     20300,
     8500,
     20300,
     /* 91 STUTTER, 92 TAPESTOP, 93 GLITCH: NOT pedal-measured. ARM emulator (tools/block_arm_bench.py, 2026-12-15), worst
      * block with HOLD on (off: 1,750 / 3,115 / 2,360): 4,100, 7,281 and 6,068 instructions, at RAT's 36,789 measured
      * cycles for 10,289, rounded up. */
     14700,
     26100,
     21700,
     /* 94 FRACTURE, 95 AUTOPAN: NOT pedal-measured. ARM emulator (tools/block_arm_bench.py, 2026-12-15), worst block:
      * FRACTURE 11,397 instructions plus 13 cycles a VDIV = 12,879 (FRACTURE 2, DRIVE 70), AUTOPAN 5,313 (10 Hz,
      * stereo side on), at RAT's 36,789 measured cycles for 10,289, rounded up. */
     46100,
     19000,
     /* 96 PITCHDLY: NOT pedal-measured. ARM emulator (tools/block_arm_bench.py, 2026-12-15), worst block 16,896 (TIME 0;
      * reverse 16,884; TIME 100: 9,442) after the freeze fix (pd_bp inlined), at RAT's 36,789
      * measured cycles for 10,289, rounded up. */
     60500,
     /* 97 RICOCHET, 98 FILTRAMP, 99 HAVOC: NOT pedal-measured, same bench and ratio. Worst block: 9,682 (HOLD on; off 7,345), 3,473
      * (off 3,151) and 8,976 (off; on 8,970) instructions, rounded up. */
     34700,
     12500,
     32100,
     /* 100 BASSDRV: NOT pedal-measured. ARM emulator (tools/block_arm_bench.py, 2026-12-15), lighter kernel (de5334c:
      * 3-tap FIR sections, degree-7 clip): worst block 17,805 (all knobs 50; all 100: 17,790; the first kernel 29,886),
      * at RAT's 36,789 measured cycles for 10,289, rounded up. */
     52100,
     /* 101 FREQOUT: NOT pedal-measured. ARM emulator (tools/block_arm_bench.py, 2026-12-15), worst block 9,303
      * (GAIN 100, TYPE SUB; 2ND: 9,241), at RAT's 36,789 measured cycles for 10,289, rounded up (estimate was 40,000). */
     33300,
     /* 102 POINT, 103 GATELOPE, 104 POWERSAG: NOT pedal-measured. ARM emulator (tools/block_arm_bench.py, 2026-12-16),
      * worst block 3,852 (POINT 40), 5,190 (GATELOPE THRESH 15, ATTACK 0; all 100: 3,910) and 3,565 (POWERSAG RANGE 100)
      * estimated cycles, at RAT's 36,789 measured cycles for 10,289, rounded up (placeholders were 16,000). */
     13800,
     18600,
     12800,
     /* 105 NASTY, 106 ENSEMBLE, 107 FLUTTER: NOT measured (no emulator or pedal here). Static count of the
      * Cortex-M4 -O2 sample loop (no division, no call): about 137, 278 and 170 instructions with every
      * branch, times 64 samples at 4 cycles each (above RAT's 3.6), rounded up. Measure with
      * tools/block_arm_bench.py and on the pedal before trusting them. */
     /* Pedal 2026-12-17 (alone in slot 1, silent, every knob 100; NASTY INTERVAL -12): NASTY 16,187,
      * ENSEMBLE 38,814, FLUTTER 15,472 after the start-up windows; silent max +2%. */
     17500,
     39200,
     15100,
     /* 108 FORMANT: NOT measured (no emulator or pedal here). Static count of the Cortex-M4 -O2 loop (clang,
      * thumbv7em): about 140 instructions a sample plus the 16-sample formant refresh (about 350, so 22 a sample);
      * FILTRAMP's loop counted the same way gives 55, against its emulator 3,473 a block. 162 x 64 x 4 cycles,
      * rounded up. Measure with tools/block_arm_bench.py (FORMANT keys) and on the pedal before trusting it. */
     /* FORMANT pedal 2026-12-17 (alone in slot 1, silent): settled 19,759 (TOUCH) / 16,718 (ON), but
      * 76,664-80,034 for about 1.5 s after every parameter change, in both modes (a knob or an
      * expression pedal on VOWEL plays it): that peak +2%. */
     81700,
     /* 109 ANTDLY (ANT DELAY): NOT pedal-measured. ARM emulator (tools/antdly_arm_bench.py, 2026-12-19, Ubuntu's
      * arm-none-eabi-gcc 13.2, not the pinned toolchain): block maximum 4,394 instructions against TAPE's 8,250 in the
      * same run = 15,019 cycles at TAPE's 28,200; +0.5 %, rounded up. Measure on the pedal (slot-load meter). */
     12900,
     /* 110 STEPS: NOT measured (no emulator or pedal here). Static count of the Cortex-M4 loop (arm-none-eabi-gcc 13.2,
      * the staged release flags): 49 instructions a sample, plus the coefficient refresh every 8 samples (56, so 7 a
      * sample) and the 64-sample flush; about 56 a sample. FORMANT's way: 56 x 64 x 4 cycles = 14,336, rounded up with
      * margin. Measure with tools/block_arm_bench.py and on the pedal (tools/record_slot_load.py) before trusting it. */
     16000,
     /* 111 SYNTH: NOT measured (no emulator or pedal here). GCC splits the loop by WAVE and OCTAVE, so no single static
      * count; summed by stage: detector (high-pass, two biquads, level, comparator) about 35 instructions a sample,
      * oscillator with PolyBLEP about 20, envelope 6, coefficient refresh 7 (50 every 8 samples), 2x filter 12, output
      * 5, plus loads and stores: about 120 a sample. FORMANT's way: 120 x 64 x 4 = 30,720, rounded up with margin.
      * Measure with tools/block_arm_bench.py and on the pedal (tools/record_slot_load.py) before trusting it. */
     38700,
     /* 112 WHAMMY at OCT UP, its default. By INTERVAL: frost_load_whammy_interval below. */
     94200,
     /* 113 GRAIN: NOT measured. Static estimate by stage (arm-none-eabi-gcc 13.2): recording about 12 instructions a
      * core sample, each playing grain about 25 (linear read, window, advance), the ECO resampler about 15 a sample.
      * HQ with DENSITY 3 (the worst case): about 90 a sample, x 64 x 4 = 23,040; ECO with DENSITY 2 about half.
      * Rounded up for HQ. Measure with tools/block_arm_bench.py and on the pedal (tools/record_slot_load.py).
      * By QUALITY: DUALECHO's costs (frost_load_mode_cost), so the default is HQ's 23,000. */
     26900,
     /* 114 PAD: NOT measured. FREEZE's pad (pedal 45,400 at 44,100 Hz) at half rate is about 22,700; the resampler
      * (about 15 instructions an output sample), SWEEP (about 12 a core sample) and AUTO (about 10) add about 5,000
      * at FREEZE's cycles per instruction: 27,700, rounded up to 30,000. Measure with tools/block_arm_bench.py
      * (PAD auto sweep) and on the pedal (tools/record_slot_load.py, AUTO on, SWEEP 100, STEREO). */
     39800,
     /* 115 HARMNY at 3RD UP, its default. By VOICE: frost_load_harmny_voice below. */
     92400,
     /* 116 BASSEQ: NOT measured. EQ-9's sections, seven bands instead of nine: EQ-9's 38,000 x 7 / 9 = 29,556,
      * rounded up. Measure with tools/block_arm_bench.py (BASSEQ bands) and on the pedal. */
     24200
};
typedef char FrostLoadCostTable[(sizeof frost_load_cost/sizeof frost_load_cost[0]==FROST_EFFECTS)?1:-1];
/* SPACE (RV-6) by MODE 0..3 (the fifth number is the removed SHIMMER mode), measured while playing (2026-11-24): 61,400 63,500
 * 81,600 97,000 106,200. 9-slot reverb work (2026-11-30): scaled by the silent
 * after/before slot-load maxima on the same pedal (ROOM 54,181 -> 47,238, HALL
 * 52,145 -> 45,694, PLATE 62,885 -> 53,898, MOD 81,909 -> 75,832, SHIMMER
 * 84,177 -> 72,763), rounded up; SPACE's default (index 19) is HALL. REVERB
 * (8) 64,375 -> 61,265 and SPRING (20) 56,072 -> 58,711 (slower: code
 * placement, not more work) scaled the same way. Re-measure while playing.
 * B1 (2026-12-01): ROOM/HALL/PLATE/MOD run at half rate; HALL measured 55,800 -> 42,300 in the
 * target chain, the other three scaled by the same ratio, rounded up; SHIMMER stays full rate.
 * 2026-12-09: SHIMMER revoiced like the SHIMMER effect and moved to half rate (long grains, no
 * splice search). ARM emulator (tools/space_arm_bench.py, block maximum): SHIMMER 30,856 ->
 * 15,456 instructions, HALL 10,603. Pedal slot-load meter (beta.4 -> beta.5, alone in slot 1,
 * silent): SHIMMER 64,607 -> 39,111 cycles, HALL 29,822 -> 29,674. Costed at HALL's
 * table/meter ratio (42,300 / 29,674 x 39,111 = 55,800; the old SHIMMER's ratio gives 55,600),
 * rounded up.
 * 2026-12-12: the SHIMMER mode was removed (its 56,000 with it). */
static const uint32_t frost_load_rv6_mode[4] FROST_XDATA={29700,30600,39400,46900};
/* NAM (FCM) by QUALITY 0 = 2X (the table's 78,000), 1 = LITE: saturation at 1x
 * without the 20-tap anti-alias filters. Pedal 2026-12-01 (stage-b3, load meter,
 * NAM alone in slot 1, two runs each): process max empty 19,284, 2X 93,676, LITE
 * 57,103, so NAM adds 74,392 (2X) and 37,819 (LITE). LITE = 78,000 x 37,819/74,392,
 * rounded up. In the full target chain NAM 2X added ~90k (overloaded run).
 * 2026-12-07: LITE is now STANDARD (1x with antiderivative anti-aliasing) and 2X
 * ENHANCED. Pedal, same method (fcm-lite-adaa-20261207, silent input, two runs):
 * NAM adds ENHANCED 76,669/76,666 and STANDARD 50,616/50,425 (old LITE on the
 * previous image 37,571/37,590). STANDARD = 78,000 x 50,616/76,669, rounded up.
 * Same day, cheaper STANDARD loop (one exponential per sample): ENHANCED 76,677/76,685,
 * STANDARD 43,069/43,074 (silent). Then the fused NAM cascades and the envelope inside
 * the STANDARD loop: ENHANCED 73,273/73,343, STANDARD 38,115/38,115 (silent).
 * STANDARD = 78,000 x 38,115/73,308, rounded up; ENHANCED keeps 78,000.
 * Unlike old LITE, STANDARD costs more when playing than silent (emulator model: about
 * +17% for the NAM block), so this entry is a silent measurement like the others. */
static const uint32_t frost_load_fcm_quality[2] FROST_XDATA={79900,44900};
/* SHIMMER by QUALITY 0 = STD (the table's value), 1 = HQ: the octave's two grains twice as
 * long (372 ms). ARM emulator (tools/shimmer_arm_bench.py, 2026-12-08): block maximum STD
 * 11,314, HQ 11,570 (STEREO 14,200) against TAPE's 8,266 = 28,200 cycles, so HQ 28,200 x 1.400
 * = 39,500, rounded up. */
static const uint32_t frost_load_shimmer_quality[2] FROST_XDATA={34400,40900};
/* SHIMMER CLOUD ON (parameter 7) skips the octave (its grains and filters) and runs only the octave's four
 * diffusers on the tank output: no more work than CLOUD OFF, so it keeps the QUALITY cost (NOT pedal-measured). */
/* REVERB (type 8) by QUALITY 0 = STD (half-rate FDN), 1 = HQ (full-rate
 * FDN, the flat table value). Emulator (tools/reverb_arm_bench.py, Unicorn
 * Cortex-M4, settled 64-sample blocks): STD max 22,565 vs HQ max 37,793
 * instructions/block (0.597x), so STD = 111,700 x 0.597 rounded up: the
 * pre-FDN cost, as it happens. NOT yet measured on the pedal. */
/* 2026-12-22 pedal (silent, settled, +2%): STD 85,577 -> 87,300; the scaled 80,300 was low. */
static const uint32_t frost_load_reverb_quality[2] FROST_XDATA={87300,116000};
/* REVERSE by QUALITY 0 = STD (core at 11,025 Hz, twelve taps), 1 = HQ (22,050 Hz, sixteen
 * taps). ARM emulator (tools/shimmer_arm_bench.py, 2026-12-10): block maximum STD 5,103,
 * HQ 9,563 instructions against TAPE's 8,266 = 28,200 cycles. Not yet measured on the pedal. */
static const uint32_t frost_load_reverse_quality[2] FROST_XDATA={17300,29300};
/* TAPE by QUALITY 0 = HQ (the echo at 22,050 Hz, the table's value), 1 = STD (11,025 Hz). ARM
 * emulator (2026-12-10): block maximum HQ 8,319, STD 5,707 instructions (0.686); HQ keeps the
 * pedal-measured 28,200 (51 instructions more, but one divide, about 14 cycles, less a half-rate
 * sample), STD = 28,200 x 5,707 / 8,266 rounded up; the old TAPE's
 * 8,266 = 28,200 cycles on the pedal scales them. STD not yet measured on the pedal. */
static const uint32_t frost_load_tape_quality[2] FROST_XDATA={33000,26000};
/* DUALECHO by QUALITY 0 = STD (11,025 Hz lines), 1 = HQ (22,050 Hz, the table's value). NOT
 * pedal-measured. ARM emulator (tools/shimmer_arm_bench.py, 2026-12-12): STEREO block maximum
 * STD 6,518, HQ 6,774 against TAPE's 8,321 (mono 4,780 / 5,408): 28,200 x 6,518 / 8,321 = 22,089
 * and 28,200 x 6,774 / 8,321 = 22,957, rounded up. */
static const uint32_t frost_load_dualecho_quality[2] FROST_XDATA={22100,26900};
/* VERBITY2 by QUALITY 0 = HQ (22,050 Hz core, five groups, the table's value), 1 = STD
 * (11,025 Hz core, the first three groups on one masked pointer). ARM emulator
 * (tools/verbity2_arm_bench.py, 2026-12-11): STEREO block maximum HQ 19,834, STD 8,896
 * (mono 18,958 / 8,042) against TAPE's 8,317 =
 * 28,200 cycles, rounded up. NOT pedal-measured. */
/* 2026-12-22 pedal (main, silent, slot alone): STD 23,643. The block total over the empty chain is higher and kept. */
static const uint32_t frost_load_verbity2_quality[2] FROST_XDATA={61500,35300};
/* LOFI by QUALITY 0 = STD (C1..C3 in effects/lofi/lofi.c), 1 = HQ (the full tank, LFOs every 16
 * steps). ARM emulator (tools/shimmer_arm_bench.py, 2026-12-10), STEREO block maximum (the
 * dearer output, as the table's value): STD 8,087, HQ 8,855 (mono 7,102 / 7,870) against TAPE's 8,266 = 28,200
 * cycles. NOT pedal-measured. */
static const uint32_t frost_load_lofi_quality[2] FROST_XDATA={22200,23900};
/* CLEARCOAT by QUALITY 0 = STD (22,050 Hz core, same network, half the lengths), 1 = HQ (44,100 Hz).
 * ARM emulator (tools/shimmer_arm_bench.py, 2026-12-11), STEREO block maximum: STD 13,202, HQ 22,455
 * (mono 12,296 / 21,805) against TAPE's 8,321 = 28,200 cycles: STD 28,200 x 13,202 / 8,321 = 44,742,
 * HQ 76,101, rounded up. NOT pedal-measured. */
/* 2026-12-22 pedal (main, silent, SELECT 16, slot alone): STD 32,076, HQ 51,230, both under the costs kept here. */
static const uint32_t frost_load_clearcoat_quality[2] FROST_XDATA={34100,52400};
#else
#include "firmware/native_frost/dsp/load_costs.h"
#ifndef FROST_LOAD_BUDGET_CYCLES
#define FROST_LOAD_BUDGET_CYCLES FROST_LOAD_BUDGET_DEFAULT
#endif
#endif
/* GRAIN by QUALITY 0 = ECO (22,050 Hz), 1 = HQ (44,100 Hz) shares DUALECHO's two numbers (STD 22,100, HQ 23,000):
 * the LARGE estimator code (frost_load_mode_cost) is at its pinned size, and a table of its own, or a RAM copy
 * of one (the RAM tail ends at the pinned frost_ovl_pool2), moved pinned addresses. NOT measured: the static
 * estimate is ECO about 15,000, HQ about 24,000 (DENSITY 3); ECO is overstated until the pedal measures it. */
/* The estimate adds in hundreds of cycles, each cost rounded up (2026-12-14), so a cost fits in 16 bits. */
#define FROST_LOAD_HUNDREDS(cycles) (((cycles)+99u)/100u)
/* WHAMMY by INTERVAL (OCT DN, 5TH DN, 4TH UP, 5TH UP, OCT UP, 2OCT UP, DIVE) and HARMNY by VOICE (3RD UP, 5TH UP,
 * 6TH UP, OCT UP, 3RD DN, OCT DN), in hundreds. Pedal 2026-12-22, each setting alone in slot 1 while playing: the larger
 * of the block total over the empty chain and the slot maximum, plus 2 %. Where the pedal pass did not play a
 * setting's worst case, the measured cost is scaled by the ARM emulator's block maximum:
 *  - 2OCT UP is 1.9 % dearer part way down the pedal than at the toe (122,600 -> 125,000);
 *  - HARMNY's shift depends on SCALE: in PENTA a 5TH UP reaches 8 semitones, costing a sixth (93,800 -> 103,800), and
 *    a 6TH UP 10 semitones, costing the octave (102,600 -> 116,700).
 * WHAMMY at a fifth up and below shares 71,800: DETUNE (69,400) can be used with any INTERVAL.
 * Beside the lookup that reads them (RAM in the release profile), so there is no copy to fill at start-up. */
#ifndef FROST_NATIVE_48K
static const uint16_t frost_load_whammy_interval[7] FROST_GAP_DATA_OR(FROST_XDATA)={718,718,718,718,942,1250,718};
static const uint16_t frost_load_harmny_voice[6] FROST_GAP_DATA_OR(FROST_XDATA)={924,1038,1167,1167,841,841};
#endif
#define FROST_LOAD_MODE_UNKNOWN 255u
/* The two lookups below run on the command path only. In the GP-5 firmware they sit in the cold tail after .text
 * (.frost_quick_cold), out of line: in LARGE (.lcode) a twelfth QUALITY effect (GRAIN) made GCC 14.2 outline
 * frost_load_mode_param there and moved the pinned LARGE addresses; the cold tail keeps .text's boot order. */
#if defined(FROST_OVERLAYS) && defined(__arm__) && defined(GP5_FIRMWARE)
#define FROST_LOAD_LOOKUP FROST_GAP_OR(__attribute__((section(".frost_quick_cold"),noinline)))
#else
#define FROST_LOAD_LOOKUP FROST_LARGE_ONLY
#endif
/* The parameter whose value changes a block's cost: SPACE MODE (3), NAM
 * QUALITY (6), SHIMMER QUALITY (6), REVERB QUALITY (3), REVERSE QUALITY (4), TAPE QUALITY (7), VERBITY2 QUALITY (5), LOFI QUALITY (6), CLEARCOAT QUALITY (3), DUALECHO QUALITY (7), GRAIN QUALITY (7), WHAMMY INTERVAL (0), HARMNY VOICE (2). */
FROST_LOAD_LOOKUP static inline unsigned frost_load_mode_param(unsigned type)
#ifndef FROST_NATIVE_48K
{ return type==FROST_RV6||type==FROST_REVERB?3u:type==FROST_FCM || type==FROST_SHIMMER?6u:type==FROST_REVERSE?4u:type==FROST_VERBITY2?5u:type==FROST_LOFI?6u:type==FROST_CLEARCOAT?3u:type==FROST_TAPE || type==FROST_DUALECHO || type==FROST_GRAIN?7u:type==FROST_WHAMMY?0u:type==FROST_HARMNY?2u:FROST_LOAD_MODE_UNKNOWN; }
#else
{ return type==FROST_RV6||type==FROST_REVERB?3u:type==FROST_SHIMMER?6u:type==FROST_REVERSE?4u:type==FROST_VERBITY2?5u:type==FROST_LOFI?6u:type==FROST_CLEARCOAT?3u:type==FROST_TAPE || type==FROST_DUALECHO || type==FROST_GRAIN?7u:type==FROST_WHAMMY?0u:type==FROST_HARMNY?2u:FROST_LOAD_MODE_UNKNOWN; }
#endif
/* How many values that parameter has. */
static inline unsigned frost_load_modes(unsigned type)
{ return type==FROST_RV6?4u:type==FROST_WHAMMY?7u:type==FROST_HARMNY?6u:2u; }
/* The overlay firmware fills these once in fw_init. Keep the original flash
 * tables and estimator placement intact; only the command-path reads move. */
#if defined(FROST_OVERLAYS) && defined(__arm__) && defined(GP5_FIRMWARE)
static uint16_t frost_load_cost_ram[FROST_EFFECT_CAPACITY] FROST_RAM_TAIL;   /* this one and the ones below: FROST_LOAD_HUNDREDS */
static uint32_t frost_load_rv6_ram[4] FROST_RAM_TAIL;
static uint32_t frost_load_fcm_ram[2] FROST_RAM_TAIL;
static uint32_t frost_load_shimmer_ram[2] FROST_RAM_TAIL;
static uint32_t frost_load_reverb_ram[2] FROST_RAM_TAIL;
static uint32_t frost_load_reverse_ram[2] FROST_RAM_TAIL;
static uint32_t frost_load_tape_ram[2] FROST_RAM_TAIL;
static uint32_t frost_load_verbity2_ram[2] FROST_RAM_TAIL;
static uint32_t frost_load_lofi_ram[2] FROST_RAM_TAIL;
static uint32_t frost_load_clearcoat_ram[2] FROST_RAM_TAIL;
static uint32_t frost_load_dualecho_ram[2] FROST_RAM_TAIL;
#endif
/* Cost, in hundreds of cycles, of type at mode (FROST_LOAD_MODE_UNKNOWN or out of range = the table's default). In
 * the cold tail with frost_load_mode_param (FROST_LOAD_LOOKUP): outlining it in DSP .text shifted the boot layout. */
FROST_LOAD_LOOKUP static inline uint32_t frost_load_mode_cost(unsigned type,unsigned mode)
{
    if(type==FROST_WHAMMY && mode<7u)return frost_load_whammy_interval[mode];
    if(type==FROST_HARMNY && mode<6u)return frost_load_harmny_voice[mode];
#if defined(FROST_OVERLAYS) && defined(__arm__) && defined(GP5_FIRMWARE)
    return type==FROST_RV6 && mode<4u?frost_load_rv6_ram[mode]:type==FROST_FCM && mode<2u?frost_load_fcm_ram[mode]:type==FROST_SHIMMER && mode<2u?frost_load_shimmer_ram[mode]:type==FROST_REVERB && mode<2u?frost_load_reverb_ram[mode]:type==FROST_REVERSE && mode<2u?frost_load_reverse_ram[mode]:type==FROST_TAPE && mode<2u?frost_load_tape_ram[mode]:type==FROST_VERBITY2 && mode<2u?frost_load_verbity2_ram[mode]:type==FROST_LOFI && mode<2u?frost_load_lofi_ram[mode]:type==FROST_CLEARCOAT && mode<2u?frost_load_clearcoat_ram[mode]:(type==FROST_DUALECHO || type==FROST_GRAIN) && mode<2u?frost_load_dualecho_ram[mode]:frost_load_cost_ram[type];
#else
    return FROST_LOAD_HUNDREDS(type==FROST_RV6 && mode<4u?frost_load_rv6_mode[mode]:type==FROST_FCM && mode<2u?frost_load_fcm_quality[mode]:type==FROST_SHIMMER && mode<2u?frost_load_shimmer_quality[mode]:type==FROST_REVERB && mode<2u?frost_load_reverb_quality[mode]:type==FROST_REVERSE && mode<2u?frost_load_reverse_quality[mode]:type==FROST_TAPE && mode<2u?frost_load_tape_quality[mode]:type==FROST_VERBITY2 && mode<2u?frost_load_verbity2_quality[mode]:type==FROST_LOFI && mode<2u?frost_load_lofi_quality[mode]:type==FROST_CLEARCOAT && mode<2u?frost_load_clearcoat_quality[mode]:(type==FROST_DUALECHO || type==FROST_GRAIN) && mode<2u?frost_load_dualecho_quality[mode]:frost_load_cost[type]);
#endif
}
/* modes[i]: SPACE MODE / NAM or SHIMMER QUALITY of slot i (FROST_LOAD_MODE_UNKNOWN = the default cost); may be NULL. */
/* In hundreds of cycles. */
uint32_t frost_load_estimate_modes(const unsigned *types,const unsigned *modes);
FROST_LARGE_ONLY uint32_t frost_load_estimate_modes(const unsigned *types,const unsigned *modes)
{
    unsigned i;uint32_t sum=FROST_LOAD_HUNDREDS(FROST_LOAD_BASE_CYCLES);
    for(i=0;i<FROST_SLOTS;++i)if(types[i]<FROST_EFFECTS)
        sum+=frost_load_mode_cost(types[i],modes?modes[i]:FROST_LOAD_MODE_UNKNOWN);
    return sum;
}
static inline uint32_t frost_load_estimate(const unsigned *types){return frost_load_estimate_modes(types,0)*100u;}
static inline int frost_load_fits(const unsigned *types){return frost_load_estimate(types)<=FROST_LOAD_BUDGET_CYCLES;}
/* LARGE when not inlined (Os outlines them once several callers use them): the resident
 * DSP flash is full (2026-12-10, 22eed33 had ~100 bytes left). Placement only. */
FROST_LARGE_ONLY static inline int frost_load_fits_modes(const unsigned *types,const unsigned *modes)
{return frost_load_estimate_modes(types,modes)<=FROST_LOAD_BUDGET_CYCLES/100u;}
#endif
