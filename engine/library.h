#ifndef FROST_LIBRARY_H
#define FROST_LIBRARY_H
/* Pedal-inspired model library: shared, data-only metadata for both processors.
 * Frost models are INSPIRED by well-known pedals and amps; they are not exact
 * or manufacturer-endorsed emulations. On-screen names are Frost's own (32n);
 * the inspirations are listed, with a trademark notice, in docs/User%20Guide.md.
 *
 * Storage convention for appended models (IDs >= FROST_LEGACY_EFFECTS): each
 * DSP float is the human control value divided by its scale, e.g. knob 0..100
 * stored as 0..100, rate 0.05..5.00 Hz stored in Hz, EQ in dB, time in ms,
 * modes as small integers. Tapers live in the DSP kernels, so the UI mapping
 * is exact and invertible and presets carry meaningful units.
 * X(label,unit,lo,hi,step,initial,scale,flags,labels) */
#include "metadata.h"
static const char *const frost_labels_ts[]={"CLASSIC","BRIGHT"};
static const char *const frost_labels_ocd[]={"LP","HP"};
static const char *const frost_labels_onoff[]={"OFF","ON"};
static const char *const frost_labels_clipper[]={"TANH","CLIP","HEAVY"};
static const char *const frost_labels_rat[]={"STD","TURBO","DIRTY"};
static const char *const frost_labels_bb[]={"OD","BOOST","DIST"};
static const char *const frost_labels_timmy[]={"CLEAR","ASYM","RAY"};
static const char *const frost_labels_deess[]={"SPLIT","WIDE"};
static const char *const frost_labels_exciter[]={"AIR","CRISP"};
static const char *const frost_labels_stutter[]={"STEADY","RAMP UP","RAMP DN"};
static const char *const frost_labels_tapestop[]={"VINYL","LINEAR"};
static const char *const frost_labels_freqout_type[]={"SUB","1ST","2ND","3RD","5TH","NAT LO","NAT HI"};
static const char *const frost_labels_freqout_dry[]={"ON","OFF"};
static const char *const frost_labels_fracture[]={"OFF","1","2","3","4"};
static const char *const frost_labels_ricochet[]={"-2 OCT","-1 OCT","-5TH","+1 OCT","+2 OCT"};
static const char *const frost_labels_filtramp[]={"WAH","LOWPASS","HIGHPASS"};
static const char *const frost_labels_steps_len[]={"4","8","16"};
static const char *const frost_labels_steps[]={"RAMP UP","RAMP DN","TRIANGLE","OCTAVES","PULSE","ARP","STAIRS","TECHNO","FUNK","GALLOP","RANDOM","RND LOOP"};
static const char *const frost_labels_steps_type[]={"LOWPASS","BANDPASS"};
static const char *const frost_labels_synth_wave[]={"SQR","SAW","PULSE","SINE","TRI"};
static const char *const frost_labels_synth_oct[]={"-2","-1","0","+1"};
static const char *const frost_labels_whammy[]={"OCT DN","5TH DN","4TH UP","5TH UP","OCT UP","2OCT UP","DIVE"};
static const char *const frost_labels_whammy_mode[]={"WHAMMY","DETUNE"};
static const char *const frost_labels_harmny_key[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static const char *const frost_labels_harmny_scale[]={"MAJ","MIN","DORIAN","MIXO","PENTA"};
static const char *const frost_labels_harmny_voice[]={"3RD UP","5TH UP","6TH UP","OCT UP","3RD DN","OCT DN"};
static const char *const frost_labels_grain_density[]={"1","2","3"};
static const char *const frost_labels_grain_pitch[]={"0.5X","1X","2X","RND OCT"};
static const char *const frost_labels_grain_quality[]={"ECO","HQ"};
static const char *const frost_labels_formant[]={"MORPH","ENGAGE","TOUCH"};
static const char *const frost_labels_slicer[]={"HALF","QUARTER","EIGHTH","16THS","GALLOP","REV GAL","OFFBEAT","TRESILLO","CLAVE","SYNCO","TRANCE","STUTTER"};
static const char *const frost_labels_clearcoat[]={"96 ROOM","107 CLUB","135 CLUB","143 CLUB","166 CLUB","189 CLUB","225 CLUB","252 CLUB","255 CLUB","323 CLUB","427 THTR","470 THTR","606 THTR","643 THTR","809 HALL","984 HALL","1541 HALL"};   /* ClearCoat's seat counts */
static const char *const frost_labels_dd3_foot[]={"BYPASS","HOLD"};
static const char *const frost_labels_rv6[]={"ROOM","HALL","PLATE","MOD"};
static const char *const frost_labels_p90[]={"SCRIPT","BLOCK"};
static const char *const frost_labels_vibe[]={"CHORUS","VIBRATO"};
static const char *const frost_labels_vb2[]={"LATCH","UNLATCH"};
static const char *const frost_labels_freeze_foot[]={"BYPASS","LATCH","MOMENT"};
static const char *const frost_labels_pickup[]={"SINGLE","HUMBKR","BASS"};
static const char *const frost_labels_ns2[]={"REDUCE","MUTE"};
static const char *const frost_labels_rotary[]={"SLOW","FAST"};
static const char *const frost_labels_fcm_quality[]={"ENHANCED","STANDARD"};   /* 0 = 2x oversampled, 1 = 1x with ADAA (was 2X, LITE) */
static const char *const frost_labels_shimmer_quality[]={"STD","HQ"};   /* SHIMMER, REVERSE */
static const char *const frost_labels_tape_quality[]={"HQ","STD"};      /* TAPE: 0 = HQ, so presets saved before the switch keep their sound */
static const char *const frost_labels_drop[]={"1/2 STEP","1 STEP","3/2 STEP","2 STEP","5/2 STEP","3 STEP"};
#define FROST_KNOB(X,label,initial) X(label,"",0,100,1,initial,1,0u,0)
#define FROST_SWITCH(X,label,hi,initial,names) X(label,"",0,hi,1,initial,1,FROST_PARAM_STEPPED,names)
/* INSTR: the trailing GTR / BASS voicing switch of a guitar model (effects/common/frost_bass.h). Always last and
 * 0 by default, so stored presets and MIDI parameter numbers keep their meaning. */
static const char *const frost_labels_instr[]={"GTR","BASS"};
#define FROST_INSTR(X) FROST_SWITCH(X,"INSTR",1,0,frost_labels_instr)
#define FROST_RATE(X,label,lo,hi,initial) X(label,"HZ",lo,hi,5,initial,100,0u,0)
#define FROST_BAND(X,label) X(label,"DB",-150,150,5,0,10,0u,0)

#define FROST_LIB_TS(X) FROST_KNOB(X,"DRIVE",50),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"LEVEL",50),FROST_SWITCH(X,"MODEL",1,0,frost_labels_ts),FROST_INSTR(X)
#define FROST_LIB_BD2(X) FROST_KNOB(X,"GAIN",40),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"LEVEL",50),FROST_INSTR(X)
#define FROST_LIB_KLON(X) FROST_KNOB(X,"GAIN",30),FROST_KNOB(X,"TREBLE",50),FROST_KNOB(X,"OUTPUT",50),FROST_INSTR(X)
#define FROST_LIB_BLUESBREAKER(X) FROST_KNOB(X,"GAIN",40),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"VOLUME",50),FROST_SWITCH(X,"MODE",2,0,frost_labels_bb),FROST_INSTR(X)
#define FROST_LIB_OCD(X) FROST_KNOB(X,"DRIVE",50),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"VOLUME",50),FROST_SWITCH(X,"PEAK",1,1,frost_labels_ocd),FROST_INSTR(X)
#define FROST_LIB_DS1(X) FROST_KNOB(X,"DIST",50),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"LEVEL",50)
#define FROST_LIB_RAT(X) FROST_KNOB(X,"DIST",50),FROST_KNOB(X,"FILTER",50),FROST_KNOB(X,"VOLUME",50),FROST_SWITCH(X,"CLIP",2,0,frost_labels_rat),FROST_INSTR(X)
#define FROST_LIB_DISTPLUS(X) FROST_KNOB(X,"DIST",50),FROST_KNOB(X,"OUTPUT",50),FROST_INSTR(X)
#define FROST_LIB_DD3(X) FROST_KNOB(X,"E.LEVEL",50),FROST_KNOB(X,"F.BACK",30),X("TIME","MS",13,800,5,320,1,0u,0), \
    FROST_SWITCH(X,"HOLD",1,0,frost_labels_onoff),FROST_SWITCH(X,"FOOT",1,0,frost_labels_dd3_foot),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff)
#define FROST_LIB_DM2(X) X("RATE","MS",20,300,5,150,1,0u,0),FROST_KNOB(X,"ECHO",50),FROST_KNOB(X,"INTENS",40),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff)
#define FROST_LIB_RV6(X) FROST_KNOB(X,"MIX",25),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"TIME",30),FROST_SWITCH(X,"MODE",3,1,frost_labels_rv6),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff)
#define FROST_LIB_SPRING(X) FROST_KNOB(X,"DWELL",40),FROST_KNOB(X,"MIX",20),FROST_KNOB(X,"TONE",60),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff)
#define FROST_LIB_PHASE90(X) FROST_RATE(X,"SPEED",10,1000,50),FROST_SWITCH(X,"VOICE",1,0,frost_labels_p90),FROST_INSTR(X)
#define FROST_LIB_CE2(X) FROST_RATE(X,"RATE",10,800,80),FROST_KNOB(X,"DEPTH",50),FROST_KNOB(X,"MIX",50),FROST_INSTR(X)
#define FROST_LIB_MISTRESS(X) FROST_RATE(X,"RATE",2,200,20),FROST_KNOB(X,"RANGE",50),FROST_KNOB(X,"COLOR",50),FROST_SWITCH(X,"MATRIX",1,0,frost_labels_onoff),FROST_INSTR(X)
#define FROST_LIB_M117(X) FROST_KNOB(X,"MANUAL",50),FROST_KNOB(X,"WIDTH",50),FROST_RATE(X,"SPEED",5,500,30),FROST_KNOB(X,"REGEN",50),FROST_INSTR(X)
#define FROST_LIB_UNIVIBE(X) FROST_RATE(X,"SPEED",30,1000,150),FROST_KNOB(X,"INTENS",70),FROST_SWITCH(X,"MODE",1,0,frost_labels_vibe),FROST_KNOB(X,"VOLUME",50),FROST_INSTR(X)
#define FROST_LIB_VB2(X) FROST_RATE(X,"RATE",10,1000,400),FROST_KNOB(X,"DEPTH",50),X("RISE","MS",150,5000,50,500,1,0u,0), \
    FROST_SWITCH(X,"MODE",1,0,frost_labels_vb2),FROST_INSTR(X)
#define FROST_LIB_TR2(X) FROST_RATE(X,"RATE",30,1200,400),FROST_KNOB(X,"WAVE",30),FROST_KNOB(X,"DEPTH",60)
#define FROST_LIB_POG(X) FROST_KNOB(X,"DRY",70),FROST_KNOB(X,"SUB OCT",40),FROST_KNOB(X,"OCT UP",40)
#define FROST_LIB_DYNACOMP(X) FROST_KNOB(X,"OUTPUT",50),FROST_KNOB(X,"SENS",50),FROST_INSTR(X)
#define FROST_LIB_COMPPLUS(X) FROST_KNOB(X,"SUSTAIN",50),FROST_KNOB(X,"LEVEL",50),FROST_KNOB(X,"BLEND",70),FROST_KNOB(X,"TONE",50), \
    FROST_SWITCH(X,"PICKUP",2,0,frost_labels_pickup)
#define FROST_LIB_GE9(X) FROST_BAND(X,"62.5"),FROST_BAND(X,"125"),FROST_BAND(X,"250"),FROST_BAND(X,"500"),FROST_BAND(X,"1K"),FROST_BAND(X,"2K"),FROST_BAND(X,"4K"),FROST_BAND(X,"8K"),FROST_BAND(X,"16K"),FROST_BAND(X,"LEVEL")
/* 32l: effects/extras */
#define FROST_LIB_ROTARY(X) FROST_SWITCH(X,"SPEED",1,0,frost_labels_rotary),FROST_KNOB(X,"DEPTH",70),FROST_KNOB(X,"BALANCE",50),FROST_KNOB(X,"LEVEL",50),FROST_INSTR(X)
#define FROST_LIB_RINGMOD(X) X("FREQ","HZ",20,2000,10,440,1,0u,0),FROST_KNOB(X,"MIX",50)
#define FROST_LIB_CRUSHER(X) X("BITS","",2,16,1,8,1,0u,0),X("RATE","KHZ",10,441,1,110,10,0u,0),FROST_KNOB(X,"MIX",100)
#define FROST_LIB_HARMTREM(X) FROST_RATE(X,"RATE",30,1200,500),FROST_KNOB(X,"DEPTH",60),FROST_KNOB(X,"LEVEL",50)
#define FROST_LIB_MUFF(X) FROST_KNOB(X,"SUSTAIN",60),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"VOLUME",50),FROST_INSTR(X)
#define FROST_LIB_BOOST(X) X("GAIN","DB",0,200,5,60,10,0u,0),FROST_SWITCH(X,"BRIGHT",1,0,frost_labels_onoff)
/* beta.14: CALI 5-BAND EQ, +/-12 dB in 0.5 dB steps */
#define FROST_BAND12(X,label) X(label,"DB",-120,120,5,0,10,0u,0)
#define FROST_LIB_CALI_EQ(X) FROST_BAND12(X,"80"),FROST_BAND12(X,"240"),FROST_BAND12(X,"750"),FROST_BAND12(X,"2.2K"), \
    FROST_BAND12(X,"6.6K"),FROST_BAND12(X,"LEVEL"),FROST_INSTR(X)
/* beta.14: PING stereo ping-pong delay; TIME up to 400 ms (two hops in the
 * 800 ms ring); TAIL last like the other delays (engine/effect.c). */
#define FROST_LIB_PINGPONG(X) X("TIME","MS",20,400,5,300,1,0u,0),FROST_KNOB(X,"F.BACK",35),FROST_KNOB(X,"E.LEVEL",50), \
    FROST_KNOB(X,"WIDTH",100),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff)
/* beta.14: SL-100 three-channel lead head; BRIGHT is part of MODE (CLEAN and
 * CRUNCH only), DEPTH is voiced per channel (8-control limit). */
static const char *const frost_labels_sl100[]={"CLEAN","CLEAN BRT","CRUNCH","CRUNCH BRT","LEAD"};
#define FROST_LIB_SL100(X) FROST_SWITCH(X,"MODE",4,4,frost_labels_sl100),FROST_KNOB(X,"GAIN",55),FROST_KNOB(X,"BASS",45), \
    FROST_KNOB(X,"MID",60),FROST_KNOB(X,"TREBLE",55),FROST_KNOB(X,"PRESENCE",50),FROST_KNOB(X,"MASTER",50),FROST_KNOB(X,"LEVEL",70)
/* effects/drives2: SD-1, MT-2, HM-2 and FZ-2 styles. MT-2 EQ is +/-15 dB in
 * 0.5 dB steps with a sweepable MID FREQ; HM-2 LOW/HIGH and FZ-2 BASS/TREBLE
 * are knobs with 50 flat. */
static const char *const frost_labels_fz2[]={"BOOST","I","II"};
#define FROST_BAND15(X,label) X(label,"DB",-150,150,5,0,10,0u,0)
#define FROST_LIB_SD1(X) FROST_KNOB(X,"DRIVE",50),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"LEVEL",50),FROST_INSTR(X)
#define FROST_LIB_MT2(X) FROST_KNOB(X,"DIST",60),FROST_BAND15(X,"LOW"),FROST_BAND15(X,"MIDDLE"),     X("MID FREQ","HZ",200,5000,20,1000,1,0u,0),FROST_BAND15(X,"HIGH"),FROST_KNOB(X,"LEVEL",50),FROST_INSTR(X)
#define FROST_LIB_HM2(X) FROST_KNOB(X,"DIST",60),FROST_KNOB(X,"LOW",50),FROST_KNOB(X,"HIGH",50),FROST_KNOB(X,"LEVEL",50),FROST_INSTR(X)
/* effects/bass: SUB is the octave below, DRY the guitar itself; LEVEL 50 = unity. */
#define FROST_LIB_BASS(X) FROST_KNOB(X,"SUB",100),FROST_KNOB(X,"DRY",0),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"LEVEL",50)
#define FROST_LIB_SHIMMER(X) FROST_KNOB(X,"DECAY",60),FROST_KNOB(X,"SHIMMER",50),FROST_KNOB(X,"MIX",35),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"SIZE",80),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff),FROST_SWITCH(X,"QUALITY",1,0,frost_labels_shimmer_quality),FROST_SWITCH(X,"CLOUD",1,0,frost_labels_onoff)
/* effects/dualecho: two parallel echoes, stereo A left / B right. TIME in ms (HQ stops at 500),
 * each line its own F.BACK; QUALITY after TAIL (0 STD 11,025 Hz, 1 HQ 22,050 Hz). */
#define FROST_LIB_DUALECHO(X) X("TIME A","MS",20,1000,5,375,1,0u,0),X("TIME B","MS",20,1000,5,500,1,0u,0),FROST_KNOB(X,"FBACK A",35),FROST_KNOB(X,"FBACK B",35),FROST_KNOB(X,"TONE",60),FROST_KNOB(X,"MIX",35),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff),FROST_SWITCH(X,"QUALITY",1,0,frost_labels_shimmer_quality)
/* effects/octavia: DRIVE into the clipper, OCTAVE plain fuzz .. rectified guitar, TONE low-pass 800 Hz .. 9 kHz, LEVEL 50 = unity. */
#define FROST_LIB_OCTAVIA(X) FROST_KNOB(X,"DRIVE",60),FROST_KNOB(X,"OCTAVE",70),FROST_KNOB(X,"TONE",60),FROST_KNOB(X,"LEVEL",50),FROST_INSTR(X)
/* effects/slicer: RATE in beats a second (2.00 = 120 BPM; tap tempo sets it like the other modulation rates), WIDTH in STEREO only. */
#define FROST_LIB_SLICER(X) FROST_SWITCH(X,"PATTERN",11,2,frost_labels_slicer),FROST_RATE(X,"RATE",50,500,200),FROST_KNOB(X,"DEPTH",100),FROST_KNOB(X,"SHAPE",25),FROST_KNOB(X,"WIDTH",0)
/* effects/opto: PEAK reduction, GAIN make-up in dB, MIX parallel, WARMTH output stage colour. */
#define FROST_LIB_OPTO(X) FROST_KNOB(X,"PEAK",50),X("GAIN","DB",-60,180,5,40,10,0u,0),FROST_KNOB(X,"MIX",100),FROST_KNOB(X,"WARMTH",20),FROST_INSTR(X)
/* effects/bassamp: DRIVE into the preamp, BLEND clean DI / preamp, BASS/MID/TREBLE EQ (50 = flat), LEVEL (50 = unity). */
#define FROST_LIB_BASSAMP(X) FROST_KNOB(X,"DRIVE",50),FROST_KNOB(X,"BLEND",50),FROST_KNOB(X,"BASS",50),FROST_KNOB(X,"MID",50),FROST_KNOB(X,"TREBLE",50),FROST_KNOB(X,"LEVEL",50)
/* effects/suboct: DIRECT clean bass, OCT 1 / OCT 2 the octave-down levels, TONE the sub filter (0 round .. 100 square). */
#define FROST_LIB_SUBOCT(X) FROST_KNOB(X,"DIRECT",100),FROST_KNOB(X,"OCT 1",70),FROST_KNOB(X,"OCT 2",0),FROST_KNOB(X,"TONE",30)
/* effects/basswah: SENS how far the filter opens, FREQ at rest in Hz, RES the peak, DECAY the envelope release in ms, BLEND dry / filter. */
#define FROST_LIB_BASSWAH(X) FROST_KNOB(X,"SENS",50),X("FREQ","HZ",80,600,10,200,1,0u,0),FROST_KNOB(X,"RES",40),X("DECAY","MS",40,600,10,150,1,0u,0),FROST_KNOB(X,"BLEND",70)
/* effects/timmy: GAIN into the clipper, BASS the 180 Hz shelf mix, TREBLE the output low-pass (1.2..14 kHz), LEVEL (50 = unity), MODE CLEAR/ASYM/RAY. */
#define FROST_LIB_TIMMY(X) FROST_KNOB(X,"GAIN",40),FROST_KNOB(X,"BASS",60),FROST_KNOB(X,"TREBLE",65),FROST_KNOB(X,"LEVEL",50),FROST_SWITCH(X,"MODE",2,0,frost_labels_timmy),FROST_INSTR(X)
/* effects/voice (DEESS): FREQ the detector band 4..10 kHz, THRESH (100 = most sensitive), DEPTH how far it cuts, MODE SPLIT/WIDE. */
#define FROST_LIB_DEESS(X) FROST_KNOB(X,"FREQ",50),FROST_KNOB(X,"THRESH",50),FROST_KNOB(X,"DEPTH",50),FROST_SWITCH(X,"MODE",1,0,frost_labels_deess)
/* effects/voice (EXCITER): TUNE where the band starts, DRIVE into the harmonics, MIX dry/harmonics, MODE AIR/CRISP. */
#define FROST_LIB_EXCITER(X) FROST_KNOB(X,"TUNE",55),FROST_KNOB(X,"DRIVE",40),FROST_KNOB(X,"MIX",35),FROST_SWITCH(X,"MODE",1,0,frost_labels_exciter)
/* The momentary effects: HOLD first and FOOT sixth, as the controller expects (slot_editor.h; FREEZE's FOOT is sixth too). */
/* effects/stutter: RATE 2..32 Hz, DUTY open part of a cycle (0 = killswitch), SLEW 0.5..15 ms, MODE the rate steady or ramping. */
#define FROST_LIB_STUTTER(X) FROST_SWITCH(X,"HOLD",1,0,frost_labels_onoff),FROST_KNOB(X,"RATE",55),FROST_KNOB(X,"DUTY",50),FROST_KNOB(X,"SLEW",15),FROST_SWITCH(X,"MODE",2,0,frost_labels_stutter),FROST_SWITCH(X,"FOOT",2,2,frost_labels_freeze_foot)
/* effects/tapestop: STOP and START times (START under 40 = at once), TONE darkens with the speed, CURVE VINYL/LINEAR. */
#define FROST_LIB_TAPESTOP(X) FROST_SWITCH(X,"HOLD",1,0,frost_labels_onoff),X("STOP","MS",40,1200,10,350,1,0u,0),X("START","MS",0,1000,10,300,1,0u,0),FROST_KNOB(X,"TONE",60),FROST_SWITCH(X,"CURVE",1,0,frost_labels_tapestop),FROST_SWITCH(X,"FOOT",2,2,frost_labels_freeze_foot)
/* effects/glitch: SIZE the looped ms, PITCH 0.5x..2x (50 = 1x), SLIP the loop wanders, MIX. */
#define FROST_LIB_GLITCH(X) FROST_SWITCH(X,"HOLD",1,0,frost_labels_onoff),X("SIZE","MS",8,90,1,45,1,0u,0),FROST_KNOB(X,"PITCH",50),FROST_KNOB(X,"SLIP",0),FROST_KNOB(X,"MIX",100),FROST_SWITCH(X,"FOOT",2,2,frost_labels_freeze_foot)
/* effects/fracture (Airwindows Fracture2): DRIVE into the folder, FRACTURE extra stages OFF..4, THRESH the fold point, TONE the output low-pass, MIX dry/folded, LEVEL (50 = unity). */
#define FROST_LIB_FRACTURE(X) FROST_KNOB(X,"DRIVE",40),FROST_SWITCH(X,"FRACTURE",4,0,frost_labels_fracture),FROST_KNOB(X,"THRESH",50),FROST_KNOB(X,"TONE",60),FROST_KNOB(X,"MIX",100),FROST_KNOB(X,"LEVEL",50)
/* effects/autopan (Airwindows AutoPan): RATE 0.05..10 Hz, DEPTH, PHASE (0 pan / 50 swirl / 100 tremolo), DRIFT how much each cycle's speed wanders. */
#define FROST_LIB_AUTOPAN(X) FROST_RATE(X,"RATE",5,1000,50),FROST_KNOB(X,"DEPTH",100),FROST_KNOB(X,"PHASE",0),FROST_KNOB(X,"DRIFT",100)
/* effects/pitchdly (Airwindows PitchDelay): TIME 35..743 ms, REGEN (past unity stays bounded), FREQ and RESO of the loop's band-pass, PITCH (50 none, ~86 octave up, ~24 octave down, under ~14 backwards), MIX (50 full dry and full wet). */
/* effects/bassdrv (Airwindows BassDrive): PRESENCE, HIGH, MID, LOW each drive their own band, DRIVE into the last clip, LEVEL (50 = the original's level). */
/* effects/freqout: GAIN level and drive of the harmonic, ONSET 40 ms .. 1.8 s swell, TYPE which harmonic, DRY OFF = the harmonic alone (EBow-like). */
#define FROST_LIB_FREQOUT(X) FROST_KNOB(X,"GAIN",65),FROST_KNOB(X,"ONSET",40),FROST_SWITCH(X,"TYPE",6,2,frost_labels_freqout_type),FROST_SWITCH(X,"DRY",1,0,frost_labels_freqout_dry)
/* effects/point (Airwindows Point): POINT -100..100 (above 0 the attack jumps out, below it is held back), SPEED how fast the fast follower reacts, LEVEL (50 = unity). */
#define FROST_LIB_POINT(X) X("POINT","",-100,100,1,40,1,0u,0),FROST_KNOB(X,"SPEED",30),FROST_KNOB(X,"LEVEL",50)
/* effects/gatelope (Airwindows Gatelope): THRESH (cubed: 10 = -60 dB, 50 = -18 dB), TREBLE and BASS how long the top and bottom hold as it closes, ATTACK (0 fastest), MIX. */
#define FROST_LIB_GATELOPE(X) FROST_KNOB(X,"THRESH",15),FROST_KNOB(X,"TREBLE",60),FROST_KNOB(X,"BASS",50),FROST_KNOB(X,"ATTACK",0),FROST_KNOB(X,"MIX",100)
/* effects/powersag (Airwindows PowerSag2): RANGE window 3 ms (30) .. 0.37 s (100), SAG -100..100 (100 full sag, 0 dry, -100 only what the sag took away), LEVEL (50 = unity). */
#define FROST_LIB_POWERSAG(X) FROST_KNOB(X,"RANGE",30),X("SAG","",-100,100,1,100,1,0u,0),FROST_KNOB(X,"LEVEL",50)
#define FROST_LIB_BASSDRV(X) FROST_KNOB(X,"PRESENCE",50),FROST_KNOB(X,"HIGH",50),FROST_KNOB(X,"MID",50),FROST_KNOB(X,"LOW",50),FROST_KNOB(X,"DRIVE",50),FROST_KNOB(X,"LEVEL",50)
#define FROST_LIB_PITCHDLY(X) FROST_KNOB(X,"TIME",60),FROST_KNOB(X,"REGEN",35),FROST_KNOB(X,"FREQ",50),FROST_KNOB(X,"RESO",0),FROST_KNOB(X,"PITCH",86),FROST_KNOB(X,"MIX",40)
/* effects/ricochet, filtramp, havoc: HOLD fifth (their kernels read it there) and FOOT sixth. */
#define FROST_LIB_RICOCHET(X) FROST_SWITCH(X,"PITCH",4,1,frost_labels_ricochet),X("RISE","MS",20,1500,5,35,1,0u,0),X("FALL","MS",20,1500,5,25,1,0u,0),FROST_KNOB(X,"MIX",100),FROST_SWITCH(X,"HOLD",1,0,frost_labels_onoff),FROST_SWITCH(X,"FOOT",2,2,frost_labels_freeze_foot)
#define FROST_LIB_FILTRAMP(X) FROST_KNOB(X,"SWEEP",85),FROST_KNOB(X,"RES",65),X("SPEED","MS",25,1200,5,35,1,0u,0),FROST_SWITCH(X,"MODE",2,0,frost_labels_filtramp),FROST_SWITCH(X,"HOLD",1,0,frost_labels_onoff),FROST_SWITCH(X,"FOOT",2,2,frost_labels_freeze_foot),FROST_INSTR(X)
/* effects/nasty (Airwindows PitchNasty): INTERVAL -12..12 whole semitones, BEND -100..100 (+/-12 semitones, smooth), GRIND the loop (0: 31 ms smooth, 100: 0.5 ms buzz), FEEDBACK, MIX, LEVEL (50 = unity). Modulation ring. */
#define FROST_LIB_NASTY(X) X("INTERVAL","",-12,12,1,7,1,0u,0),X("BEND","",-100,100,1,0,1,0u,0),FROST_KNOB(X,"GRIND",25),FROST_KNOB(X,"FEEDBACK",0),FROST_KNOB(X,"MIX",50),FROST_KNOB(X,"LEVEL",50)
/* effects/ensemble (Airwindows ChorusEnsemble): SPEED (50: 0.9 Hz, 100: 7 Hz), DEPTH (base delay up to 400 samples, 67 = the original default), MIX (0 dry, 100 voices only). Modulation ring. */
#define FROST_LIB_ENSEMBLE(X) FROST_KNOB(X,"SPEED",50),FROST_KNOB(X,"DEPTH",67),FROST_KNOB(X,"MIX",80),FROST_INSTR(X)
/* effects/flutter (Airwindows Flutter2): FLUTTER depth (50: up to 11 samples, 100: up to 180), SPEED (each cycle a random 24..98 % of it), MIX. Modulation ring. */
#define FROST_LIB_FLUTTER(X) FROST_KNOB(X,"FLUTTER",50),FROST_KNOB(X,"SPEED",50),FROST_KNOB(X,"MIX",100),FROST_INSTR(X)
#define FROST_LIB_HAVOC(X) X("TIME","MS",20,90,1,55,1,0u,0),FROST_KNOB(X,"CHAOS",60),FROST_KNOB(X,"TONE",45),FROST_KNOB(X,"TAIL",55),FROST_SWITCH(X,"HOLD",1,0,frost_labels_onoff),FROST_SWITCH(X,"FOOT",2,2,frost_labels_freeze_foot)
/* effects/formant: VOWEL/TARGET 0..100 (A 0, E 25, I 50, O 75, U 100), GLIDE 10..2000 ms, RES, HOLD fifth and FOOT sixth
 * like FILTRAMP, then SHIFT -12..12 semitones, MODE MORPH/ENGAGE/TOUCH, MIX, LEVEL (50 = unity). */
/* effects/antdly: ANT DELAY, a slapback in the delay ring's tail (beside SHIMMER). TIME 40..165 ms, LEVEL (echo,
 * dry at unity), REPEAT 0..100 (0.6 a pass at 100; 0 = one slap), TONE (repeats 1.5..8 kHz). */
/* effects/steps: STEPS 4/8/16, PATTERN, RATE in beats a second (tap tempo), FREQ (100 Hz .. 4 kHz), DEPTH (0..5 octaves),
 * RESO, GLIDE (1..200 ms), TYPE LOWPASS/BANDPASS, MIX. */
#define FROST_LIB_STEPS(X) FROST_SWITCH(X,"STEPS",2,2,frost_labels_steps_len),FROST_SWITCH(X,"PATTERN",11,7,frost_labels_steps),FROST_RATE(X,"RATE",50,500,200),FROST_KNOB(X,"FREQ",30),FROST_KNOB(X,"DEPTH",60),FROST_KNOB(X,"RESO",60),FROST_KNOB(X,"GLIDE",20),FROST_SWITCH(X,"TYPE",1,0,frost_labels_steps_type),FROST_KNOB(X,"MIX",100)
/* effects/synth: WAVE SQR/SAW/PULSE, OCTAVE -2/-1/0/+1, CUTOFF (100 Hz .. 8 kHz), RESO, ENV (0..5 octaves), DECAY (20..2000 ms),
 * GLIDE (0..300 ms), MIX, LEVEL (50 = unity). */
#define FROST_LIB_SYNTH(X) FROST_SWITCH(X,"WAVE",4,1,frost_labels_synth_wave),FROST_SWITCH(X,"OCTAVE",3,2,frost_labels_synth_oct),FROST_KNOB(X,"CUTOFF",30),FROST_KNOB(X,"RESO",50),FROST_KNOB(X,"ENV",60),FROST_KNOB(X,"DECAY",40),FROST_KNOB(X,"GLIDE",0),FROST_KNOB(X,"MIX",100),FROST_KNOB(X,"LEVEL",50)
/* effects/whammy: INTERVAL at the toe, PEDAL heel..toe, EXP (expression pedal sets PEDAL), MODE WHAMMY/DETUNE, MIX, LEVEL (50 = unity). */
#define FROST_LIB_WHAMMY(X) FROST_SWITCH(X,"INTERVAL",6,4,frost_labels_whammy),FROST_KNOB(X,"PEDAL",100),FROST_SWITCH(X,"EXP",1,1,frost_labels_onoff),FROST_SWITCH(X,"MODE",1,0,frost_labels_whammy_mode),FROST_KNOB(X,"MIX",100),FROST_KNOB(X,"LEVEL",50)
/* effects/grain: TIME 20..1000 ms (HQ to 480), SIZE 20..200 ms, DENSITY 1/2/3, PITCH 0.5X/1X/2X/RND OCT, REVERSE, SPRAY, FEEDBACK,
 * QUALITY ECO (22,050 Hz, about 1 s) / HQ (44,100 Hz, about 0.5 s), MIX. */
/* effects/pad: FREEZE's seven (HOLD first, FOOT sixth, as the controller expects), then AUTO, SWEEP 0..100, SPEED 0..100. */
#define FROST_LIB_PAD(X) FROST_SWITCH(X,"HOLD",1,0,frost_labels_onoff),FROST_KNOB(X,"RISE",25),FROST_KNOB(X,"FALL",40),FROST_KNOB(X,"TONE",65),FROST_KNOB(X,"LEVEL",60),FROST_SWITCH(X,"FOOT",2,1,frost_labels_freeze_foot),FROST_SWITCH(X,"STACK",1,0,frost_labels_onoff),FROST_SWITCH(X,"AUTO",1,1,frost_labels_onoff),FROST_KNOB(X,"SWEEP",40),FROST_KNOB(X,"SPEED",30)
/* effects/harmny: KEY C..B, SCALE MAJ/MIN/DORIAN/MIXO/PENTA, VOICE 3RD UP/5TH UP/6TH UP/OCT UP/3RD DN/OCT DN, TRACK, MIX, LEVEL (50 = unity). */
/* effects/basseq: the GEB-7's seven bands 50 Hz .. 10 kHz, +/-15 dB each, then LEVEL +/-15 dB. */
#define FROST_LIB_BASSEQ(X) FROST_BAND(X,"50"),FROST_BAND(X,"120"),FROST_BAND(X,"400"),FROST_BAND(X,"500"),FROST_BAND(X,"800"),FROST_BAND(X,"4.5K"),FROST_BAND(X,"10K"),FROST_BAND(X,"LEVEL")
#define FROST_LIB_HARMNY(X) FROST_SWITCH(X,"KEY",11,0,frost_labels_harmny_key),FROST_SWITCH(X,"SCALE",4,0,frost_labels_harmny_scale),FROST_SWITCH(X,"VOICE",5,0,frost_labels_harmny_voice),FROST_KNOB(X,"TRACK",50),FROST_KNOB(X,"MIX",50),FROST_KNOB(X,"LEVEL",50)
#define FROST_LIB_GRAIN(X) X("TIME","MS",20,1000,1,300,1,0u,0),X("SIZE","MS",20,200,1,80,1,0u,0),FROST_SWITCH(X,"DENSITY",2,1,frost_labels_grain_density),FROST_SWITCH(X,"PITCH",3,1,frost_labels_grain_pitch),FROST_KNOB(X,"REVERSE",0),FROST_KNOB(X,"SPRAY",20),FROST_KNOB(X,"FEEDBACK",30),FROST_SWITCH(X,"QUALITY",1,0,frost_labels_grain_quality),FROST_KNOB(X,"MIX",50)
#define FROST_LIB_ANTDLY(X) X("TIME","MS",40,165,1,110,1,0u,0),FROST_KNOB(X,"LEVEL",45),FROST_KNOB(X,"REPEAT",0),FROST_KNOB(X,"TONE",50)
#define FROST_LIB_FORMANT(X) FROST_KNOB(X,"VOWEL",75),FROST_KNOB(X,"TARGET",25),X("GLIDE","MS",10,2000,10,250,1,0u,0),FROST_KNOB(X,"RES",50),FROST_SWITCH(X,"HOLD",1,0,frost_labels_onoff),FROST_SWITCH(X,"FOOT",2,2,frost_labels_freeze_foot),X("SHIFT","",-12,12,1,0,1,0u,0),FROST_SWITCH(X,"MODE",2,0,frost_labels_formant),FROST_KNOB(X,"MIX",100),FROST_KNOB(X,"LEVEL",50)
/* effects/tape_sat: a tape-recording colour, not an echo. DRIVE record gain,
 * BIAS even-harmonic warmth (100 = symmetric), TONE gap-loss brightness,
 * MIX dry/tape, LEVEL 50 = unity. */
/* effects/freeze: HOLD freezes 186 ms of the guitar as a pad; RISE 10 ms .. 2 s, FALL 20 ms .. 4 s,
 * TONE the pad's low-pass (800 Hz .. 16 kHz), LEVEL the pad over the dry guitar (always at unity),
 * STACK adds the sounding pad into the next freeze. */
#define FROST_LIB_FREEZE(X) FROST_SWITCH(X,"HOLD",1,0,frost_labels_onoff),FROST_KNOB(X,"RISE",25),FROST_KNOB(X,"FALL",40),FROST_KNOB(X,"TONE",65),FROST_KNOB(X,"LEVEL",60),FROST_SWITCH(X,"FOOT",2,1,frost_labels_freeze_foot),FROST_SWITCH(X,"STACK",1,0,frost_labels_onoff)
/* effects/reverse: TIME the swell's length (ms), SHAPE from a gated reverb (0) to the reverse
 * swell (100), MIX dry / wash, TONE the wash's low-pass (1 .. 9 kHz). */
#define FROST_LIB_REVERSE(X) X("TIME","MS",100,700,5,400,1,0u,0),FROST_KNOB(X,"SHAPE",75),FROST_KNOB(X,"MIX",50),FROST_KNOB(X,"TONE",60),FROST_SWITCH(X,"QUALITY",1,0,frost_labels_shimmer_quality)
/* effects/lofi: DECAY tank gain, WEAR wow / flutter / saturation / hiss, TONE the tape's top
 * (700 Hz .. 4.2 kHz), MIX dry / wet, SIZE the four lines (55 .. 100 %); TAIL last (engine). */
#define FROST_LIB_LOFI(X) FROST_KNOB(X,"DECAY",55),FROST_KNOB(X,"WEAR",45),FROST_KNOB(X,"TONE",45),FROST_KNOB(X,"MIX",35),FROST_KNOB(X,"SIZE",70),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff),FROST_SWITCH(X,"QUALITY",1,0,frost_labels_shimmer_quality)
/* effects/verbity2: Airwindows Verbity2 port (MIT). SIZE room size, DECAY
 * regeneration, TONE brightness (original Darkness inverted), MIX crossfade. */
#define FROST_LIB_VERBITY2(X) FROST_KNOB(X,"SIZE",50),FROST_KNOB(X,"DECAY",50),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"MIX",35),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff),FROST_SWITCH(X,"QUALITY",1,0,frost_labels_tape_quality)
/* effects/duckverb: DECAY the hall's RT60 (0.4 .. 12.8 s), TONE its damping (1.2 .. 11.8 kHz),
 * DUCK how far the wet drops while you play (100 = -22 dB, never muted), RELEASE how slowly it
 * blooms back (60 ms .. 1.5 s), MIX dry / wet; TAIL last (engine). */
#define FROST_LIB_DUCKVERB(X) FROST_KNOB(X,"DECAY",60),FROST_KNOB(X,"TONE",50),FROST_KNOB(X,"DUCK",70),FROST_KNOB(X,"RELEASE",40),FROST_KNOB(X,"MIX",40),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff)
/* effects/clearcoat: Airwindows ClearCoat port (MIT). SELECT one of the original's 17 rooms (96 seat room
 * .. 1541 seat hall, 5..203 ms), MIX full crossfade; TAIL last (engine). */
/* effects/clipper: DRIVE 0..36 dB (HEAVY +12), TONE low-pass 1.5..12 kHz, LEVEL (50 = unity), TYPE. */
/* effects/linesel: levels of the two ways out, 100 = unity. */
#define FROST_LIB_LINESEL(X) X("FX LEVEL","",0,150,1,100,1,0u,0),X("OUT LEVEL","",0,150,1,100,1,0u,0)
/* effects/rainsel: levels of the clean guitar and of the blocks before it, 100 = unity. 50 + 50: no jump when switched. */
#define FROST_LIB_RAINSEL(X) X("DRY","",0,150,1,50,1,0u,0),X("WET","",0,150,1,50,1,0u,0)
/* effects/split: levels of the two paths, 100 = unity; 50 + 50: in STEREO with WIDTH 100 each side plays at unity. */
#define FROST_LIB_SPLIT(X) X("AMP A","",0,150,1,50,1,0u,0),X("AMP B","",0,150,1,50,1,0u,0),FROST_KNOB(X,"WIDTH",100)
/* effects/doubler: TIGHT (10..16 .. 10..40 ms), DETUNE (1..8 cents of drift), MIX (constant power), WIDTH (STEREO). */
#define FROST_LIB_DOUBLER(X) FROST_KNOB(X,"TIGHT",40),FROST_KNOB(X,"DETUNE",40),FROST_KNOB(X,"MIX",50),FROST_KNOB(X,"WIDTH",100)
#define FROST_LIB_CLIPPER(X) FROST_KNOB(X,"DRIVE",50),FROST_KNOB(X,"TONE",60),FROST_KNOB(X,"LEVEL",50),FROST_SWITCH(X,"TYPE",2,0,frost_labels_clipper),FROST_INSTR(X)
#define FROST_LIB_CLEARCOAT(X) FROST_SWITCH(X,"SELECT",16,8,frost_labels_clearcoat),FROST_KNOB(X,"MIX",35),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff),FROST_SWITCH(X,"QUALITY",1,0,frost_labels_shimmer_quality)
#define FROST_LIB_TAPESAT(X) FROST_KNOB(X,"DRIVE",40),FROST_KNOB(X,"BIAS",50),FROST_KNOB(X,"TONE",60),FROST_KNOB(X,"MIX",100),FROST_KNOB(X,"LEVEL",50)
#define FROST_LIB_WAH(X) FROST_KNOB(X,"PEDAL",50),FROST_KNOB(X,"Q",50),FROST_KNOB(X,"LEVEL",50),FROST_SWITCH(X,"EXP",1,1,frost_labels_onoff),FROST_INSTR(X)
#define FROST_LIB_FZ2(X) FROST_KNOB(X,"GAIN",60),FROST_KNOB(X,"BASS",50),FROST_KNOB(X,"TREBLE",50),FROST_KNOB(X,"LEVEL",50),     FROST_SWITCH(X,"MODE",2,1,frost_labels_fz2),FROST_INSTR(X)
#define FROST_LIB_SWELL(X) X("ATTACK","MS",50,3000,10,600,1,0u,0),FROST_KNOB(X,"SENS",50),FROST_KNOB(X,"LEVEL",50)
#define FROST_LIB_DROP(X) FROST_SWITCH(X,"DROP",5,0,frost_labels_drop),FROST_KNOB(X,"MIX",100)
#ifndef FROST_NATIVE_48K
#define FROST_LIB_FCM(X) X("MODEL","",0,63,1,0,1,FROST_PARAM_STEPPED,0),X("GAIN","DB",-120,120,5,0,10,0u,0),FROST_KNOB(X,"LEVEL",50),X("BASS","DB",-120,120,5,0,10,0u,0),X("MIDDLE","DB",-120,120,5,0,10,0u,0),X("TREBLE","DB",-120,120,5,0,10,0u,0),FROST_SWITCH(X,"QUALITY",1,0,frost_labels_fcm_quality)
#define FROST_FCM_TITLE "NAM FCM CAPTURE"
#else
#define FROST_LIB_FCM(X) X("MODEL","",0,30,1,0,1,FROST_PARAM_STEPPED,0),X("GAIN","DB",-120,120,5,0,10,0u,0),FROST_KNOB(X,"LEVEL",50)
#define FROST_FCM_TITLE "NATIVE NAM A2"
#endif
#define FROST_LIB_NS2(X) FROST_KNOB(X,"THRESH",40),FROST_KNOB(X,"DECAY",40),FROST_SWITCH(X,"MODE",1,0,frost_labels_ns2)


static const char *const frost_labels_ns1x[]={"REDUCE","GATE","MUTE"};
static const char *const frost_labels_slope[]={"12 DB","24 DB"};
static const char *const frost_labels_aw3[]={"UP","DOWN","SHARP","HUMAN","TEMPO"};
static const char *const frost_labels_vowels[]={"A","E","I","O","U"};
static const char *const frost_labels_foxx[]={"6 STAGE","10 STAGE"};
static const char *const frost_labels_phase_mode[]={"AUTO","MANUAL"};
/* Append ENHANCE: existing mode 2 presets must remain PIEZO. */
static const char *const frost_labels_acoustic[]={"STANDARD","JUMBO","PIEZO","ENHANCE"};
#define FROST_LIB_NS1X(X) FROST_KNOB(X,"THRESH",40),FROST_KNOB(X,"DECAY",35),FROST_KNOB(X,"DAMP",90),FROST_SWITCH(X,"MODE",2,0,frost_labels_ns1x)
#define FROST_LIB_MULTIBAND(X) X("LOW THR","DB",-600,0,10,-240,10,0u,0),X("MID THR","DB",-600,0,10,-240,10,0u,0),X("HI THR","DB",-600,0,10,-240,10,0u,0),X("RATIO","",10,100,5,40,10,0u,0),X("ATTACK","MS",1,100,1,10,1,0u,0),X("RELEASE","MS",20,1000,10,200,1,0u,0),FROST_KNOB(X,"MIX",100),FROST_KNOB(X,"LEVEL",50)
#define FROST_LIB_HLPF(X) X("HP FREQ","HZ",20,18000,10,80,1,0u,0),X("HP Q","",50,200,1,71,100,0u,0),X("LP FREQ","HZ",20,18000,100,18000,1,0u,0),X("LP Q","",50,200,1,71,100,0u,0),FROST_SWITCH(X,"HP SLOPE",1,0,frost_labels_slope),FROST_SWITCH(X,"LP SLOPE",1,0,frost_labels_slope)
#define FROST_LIB_LOWPASS(X) X("FREQ","HZ",20,18000,100,8000,1,0u,0),X("Q","",50,200,1,71,100,0u,0),FROST_SWITCH(X,"SLOPE",1,0,frost_labels_slope)
#define FROST_LIB_AUTOWAH(X) FROST_KNOB(X,"SENS",50),FROST_KNOB(X,"MANUAL",25),X("DECAY","MS",10,1000,10,250,1,0u,0),FROST_SWITCH(X,"MODE",4,0,frost_labels_aw3),FROST_SWITCH(X,"VOWEL 1",4,0,frost_labels_vowels),FROST_SWITCH(X,"VOWEL 2",4,3,frost_labels_vowels),FROST_RATE(X,"RATE",25,500,100),FROST_KNOB(X,"MIX",100),FROST_INSTR(X)
#define FROST_LIB_TREBLE_BOOST(X) FROST_KNOB(X,"BOOST",60),FROST_KNOB(X,"RANGE",80),FROST_KNOB(X,"LEVEL",50)
#define FROST_LIB_FOXX(X) FROST_RATE(X,"SPEED",5,800,40),FROST_KNOB(X,"DEPTH",65),FROST_KNOB(X,"REGEN",20),FROST_SWITCH(X,"STAGES",1,1,frost_labels_foxx),FROST_KNOB(X,"MANUAL",50),FROST_SWITCH(X,"MODE",1,0,frost_labels_phase_mode),FROST_KNOB(X,"MIX",100),FROST_INSTR(X)
#define FROST_LIB_TAPE(X) X("TIME","MS",20,800,5,350,1,0u,0),FROST_KNOB(X,"REPEAT",40),FROST_KNOB(X,"MIX",30),FROST_KNOB(X,"WOW",35),FROST_KNOB(X,"AGE",40),FROST_KNOB(X,"DRIVE",30),FROST_SWITCH(X,"TAIL",1,0,frost_labels_onoff),FROST_SWITCH(X,"QUALITY",1,0,frost_labels_tape_quality)
#define FROST_LIB_VINTAGE_FUZZ(X) FROST_KNOB(X,"FUZZ",65),FROST_KNOB(X,"VOL",50),FROST_KNOB(X,"BIAS",50),FROST_INSTR(X)
#define FROST_LIB_ACOUSTIC(X) FROST_KNOB(X,"BODY",50),FROST_KNOB(X,"TOP",60),FROST_SWITCH(X,"MODE",3,0,frost_labels_acoustic),FROST_KNOB(X,"MIX",100),FROST_KNOB(X,"LEVEL",50)
#define FROST_AMP_CONTROLS(X,detail,gain,master,level) FROST_KNOB(X,"GAIN",gain),FROST_KNOB(X,"BASS",50),FROST_KNOB(X,"MID",50),FROST_KNOB(X,"TREBLE",50),FROST_KNOB(X,detail,50),FROST_KNOB(X,"MASTER",master),FROST_KNOB(X,"LEVEL",level)
#define FROST_LIB_DELUXE(X) FROST_AMP_CONTROLS(X,"BRIGHT",40,60,57)
#define FROST_LIB_TWIN(X) FROST_AMP_CONTROLS(X,"BRIGHT",35,50,50)
#define FROST_LIB_AC30(X) FROST_AMP_CONTROLS(X,"CUT",45,60,57)
#define FROST_LIB_JC120(X) FROST_AMP_CONTROLS(X,"BRIGHT",35,50,50)
#define FROST_LIB_JCM800(X) FROST_AMP_CONTROLS(X,"PRESENCE",50,50,50)
#define FROST_LIB_RECTIFIER(X) FROST_AMP_CONTROLS(X,"PRESENCE",50,50,50)
#define FROST_LIB_5150(X) FROST_AMP_CONTROLS(X,"PRESENCE",50,50,50)

#define FROST_LIB_DSP(label,unit,lo,hi,step,initial,scale,flags,labels) \
    {label,(float)(lo)/(float)(scale),(float)(hi)/(float)(scale),(float)(initial)/(float)(scale),flags}
#define FROST_LIB_CONTROL(label,unit,lo,hi,step,initial,scale,flags,labels) \
    {label,unit,lo,hi,step,initial,scale,labels}
/* Parameter count of a list (constant expression; the literal is not evaluated). */
#define FROST_LIB_COUNT(LIST) ((unsigned)(sizeof((FrostParameter[]){LIST(FROST_LIB_DSP)})/sizeof(FrostParameter)))

/* Model table order equals appended effect IDs. M(id,short,title,LIST,category) */
enum { FROST_CATEGORY_OVERDRIVE, FROST_CATEGORY_DISTORTION, FROST_CATEGORY_DELAY, FROST_CATEGORY_REVERB,
       FROST_CATEGORY_MODULATION, FROST_CATEGORY_DYNAMICS, FROST_CATEGORY_UTILITY, FROST_CATEGORY_AMP, FROST_CATEGORY_PITCH, FROST_CATEGORIES };
#define FROST_LIBRARY_MODELS(M) \
    M(FROST_TS,"SCREAM","SCREAMING MID OD",FROST_LIB_TS,FROST_CATEGORY_OVERDRIVE) \
    M(FROST_BD2,"BLUESY","BLUESY CRUNCH OD",FROST_LIB_BD2,FROST_CATEGORY_OVERDRIVE) \
    M(FROST_KLON,"HORSE","GOLDEN HORSE OD",FROST_LIB_KLON,FROST_CATEGORY_OVERDRIVE) \
    M(FROST_BLUESBREAKER,"BREAK","BRITISH BREAKUP OD",FROST_LIB_BLUESBREAKER,FROST_CATEGORY_OVERDRIVE) \
    M(FROST_OCD,"OBSESS","OBSESSIVE DRIVE",FROST_LIB_OCD,FROST_CATEGORY_OVERDRIVE) \
    M(FROST_DS1,"ORANGE","ORANGE BOX DIST",FROST_LIB_DS1,FROST_CATEGORY_DISTORTION) \
    M(FROST_RAT,"MOUSE","MOUSE DISTORTION",FROST_LIB_RAT,FROST_CATEGORY_DISTORTION) \
    M(FROST_DISTPLUS,"PLUS","PLUS DISTORTION",FROST_LIB_DISTPLUS,FROST_CATEGORY_DISTORTION) \
    M(FROST_DD3,"DIGI","DIGITAL DELAY",FROST_LIB_DD3,FROST_CATEGORY_DELAY) \
    M(FROST_DM2,"BBD","BUCKET BRIGADE DELAY",FROST_LIB_DM2,FROST_CATEGORY_DELAY) \
    M(FROST_RV6,"SPACE","SPACE REVERB 4 MODES",FROST_LIB_RV6,FROST_CATEGORY_REVERB) \
    M(FROST_SPRING,"SPRING","TUBE SPRING REVERB",FROST_LIB_SPRING,FROST_CATEGORY_REVERB) \
    M(FROST_PHASE90,"PHASE","SCRIPT PHASER",FROST_LIB_PHASE90,FROST_CATEGORY_MODULATION) \
    M(FROST_CE2,"WARM","WARM BBD CHORUS",FROST_LIB_CE2,FROST_CATEGORY_MODULATION) \
    M(FROST_MISTRESS,"LADY","ELECTRIC LADY FLANGE",FROST_LIB_MISTRESS,FROST_CATEGORY_MODULATION) \
    M(FROST_M117,"JET","JET FLANGER",FROST_LIB_M117,FROST_CATEGORY_MODULATION) \
    M(FROST_UNIVIBE,"VIBE","PHOTOCELL VIBE",FROST_LIB_UNIVIBE,FROST_CATEGORY_MODULATION) \
    M(FROST_VB2,"WARBLE","WARBLE VIBRATO",FROST_LIB_VB2,FROST_CATEGORY_MODULATION) \
    M(FROST_TR2,"TREM","CLASSIC TREMOLO",FROST_LIB_TR2,FROST_CATEGORY_MODULATION) \
    M(FROST_POG,"OCTAVE","POLYPHONIC OCTAVER",FROST_LIB_POG,FROST_CATEGORY_PITCH) \
    M(FROST_DYNACOMP,"SQUASH","SQUASH COMP",FROST_LIB_DYNACOMP,FROST_CATEGORY_DYNAMICS) \
    M(FROST_COMPPLUS,"BLEND","BLEND COMP",FROST_LIB_COMPPLUS,FROST_CATEGORY_DYNAMICS) \
    M(FROST_GE9,"EQ-9","9-BAND GRAPHIC EQ",FROST_LIB_GE9,FROST_CATEGORY_DYNAMICS) \
    M(FROST_NS2,"NOISE","NOISE SUPPRESSOR",FROST_LIB_NS2,FROST_CATEGORY_DYNAMICS) \
    M(FROST_FCM,"NAM",FROST_FCM_TITLE,FROST_LIB_FCM,FROST_CATEGORY_AMP) \
    M(FROST_DROP,"DROP","DROP TUNE",FROST_LIB_DROP,FROST_CATEGORY_PITCH) \
    M(FROST_NS1X,"NOISEX","ADAPTIVE SUPPRESSOR",FROST_LIB_NS1X,FROST_CATEGORY_DYNAMICS) \
    M(FROST_MULTIBAND,"MB-CMP","THREE BAND COMPRESSOR",FROST_LIB_MULTIBAND,FROST_CATEGORY_DYNAMICS) \
    M(FROST_HLPF,"HLPF","HIGH/LOW PASS",FROST_LIB_HLPF,FROST_CATEGORY_UTILITY) \
    M(FROST_LOWPASS,"LPF","LOW PASS FILTER",FROST_LIB_LOWPASS,FROST_CATEGORY_UTILITY) \
    M(FROST_AUTOWAH,"ENVWAH","ENVELOPE AUTO WAH",FROST_LIB_AUTOWAH,FROST_CATEGORY_MODULATION) \
    M(FROST_TREBLE_BOOST,"RANGER","TREBLE RANGER BOOST",FROST_LIB_TREBLE_BOOST,FROST_CATEGORY_OVERDRIVE) \
    M(FROST_FOXX,"FOXY","FOXY FOOT PHASER",FROST_LIB_FOXX,FROST_CATEGORY_MODULATION) \
    M(FROST_TAPE,"TAPE","TAPE ECHO",FROST_LIB_TAPE,FROST_CATEGORY_DELAY) \
    M(FROST_VINTAGE_FUZZ,"FACE","ROUND FACE FUZZ",FROST_LIB_VINTAGE_FUZZ,FROST_CATEGORY_DISTORTION) \
    M(FROST_ACOUSTIC,"ACOUST","ACOUSTIC SIMULATOR",FROST_LIB_ACOUSTIC,FROST_CATEGORY_UTILITY) \
    M(FROST_DELUXE,"US-DLX","US DELUXE CLEAN",FROST_LIB_DELUXE,FROST_CATEGORY_AMP) \
    M(FROST_TWIN,"US-DBL","US DOUBLE CLEAN",FROST_LIB_TWIN,FROST_CATEGORY_AMP) \
    M(FROST_AC30,"CHIME","BRIT CHIME 30",FROST_LIB_AC30,FROST_CATEGORY_AMP) \
    M(FROST_JC120,"JAZZ","JAZZ CLEAN 120",FROST_LIB_JC120,FROST_CATEGORY_AMP) \
    M(FROST_JCM800,"UK-800","BRIT 800 CRUNCH",FROST_LIB_JCM800,FROST_CATEGORY_AMP) \
    M(FROST_RECTIFIER,"CALI","CALI HIGH GAIN",FROST_LIB_RECTIFIER,FROST_CATEGORY_AMP) \
    M(FROST_5150,"BROWN","BROWN SOUND HIGH GAIN",FROST_LIB_5150,FROST_CATEGORY_AMP) \
    M(FROST_ROTARY,"ROTARY","ROTARY SPEAKER",FROST_LIB_ROTARY,FROST_CATEGORY_MODULATION) \
    M(FROST_RINGMOD,"RING","RING MODULATOR",FROST_LIB_RINGMOD,FROST_CATEGORY_MODULATION) \
    M(FROST_CRUSHER,"CRUSH","BIT CRUSHER",FROST_LIB_CRUSHER,FROST_CATEGORY_DISTORTION) \
    M(FROST_HARMTREM,"H-TREM","HARMONIC TREMOLO",FROST_LIB_HARMTREM,FROST_CATEGORY_MODULATION) \
    M(FROST_MUFF,"BIG PI","BIG PI FUZZ",FROST_LIB_MUFF,FROST_CATEGORY_DISTORTION) \
    M(FROST_BOOST,"BOOST","CLEAN BOOST",FROST_LIB_BOOST,FROST_CATEGORY_OVERDRIVE) \
    M(FROST_SWELL,"SWELL","VOLUME SWELL",FROST_LIB_SWELL,FROST_CATEGORY_DYNAMICS) \
    M(FROST_CALI_EQ,"CALIEQ","CALI 5-BAND EQ",FROST_LIB_CALI_EQ,FROST_CATEGORY_DYNAMICS) \
    M(FROST_PINGPONG,"PING","PING PONG DELAY",FROST_LIB_PINGPONG,FROST_CATEGORY_DELAY) \
    M(FROST_SL100,"SL-100","SUPER LEAD 100",FROST_LIB_SL100,FROST_CATEGORY_AMP)     M(FROST_SD1,"YELLOW","SUPER YELLOW OD",FROST_LIB_SD1,FROST_CATEGORY_OVERDRIVE)     M(FROST_MT2,"MEGA","MEGA METAL DIST",FROST_LIB_MT2,FROST_CATEGORY_DISTORTION)     M(FROST_HM2,"SAW","SWEDISH SAW DIST",FROST_LIB_HM2,FROST_CATEGORY_DISTORTION)     M(FROST_FZ2,"BLAST","BLAST FUZZ",FROST_LIB_FZ2,FROST_CATEGORY_DISTORTION)     M(FROST_BASS,"BASS","BASS SIMULATOR",FROST_LIB_BASS,FROST_CATEGORY_PITCH)     M(FROST_WAH,"WAH","CLASSIC WAH",FROST_LIB_WAH,FROST_CATEGORY_MODULATION)     M(FROST_SHIMMER,"SHIMMER","SHIMMER CLOUD REVERB",FROST_LIB_SHIMMER,FROST_CATEGORY_REVERB)     M(FROST_TAPESAT,"TAPESAT","TAPE SATURATOR",FROST_LIB_TAPESAT,FROST_CATEGORY_OVERDRIVE)     M(FROST_FREEZE,"FREEZE","FREEZE PAD",FROST_LIB_FREEZE,FROST_CATEGORY_REVERB)     M(FROST_REVERSE,"REVERSE","REVERSE REVERB",FROST_LIB_REVERSE,FROST_CATEGORY_REVERB)     M(FROST_LOFI,"LOFI","LOFI TAPE",FROST_LIB_LOFI,FROST_CATEGORY_REVERB)     M(FROST_VERBITY2,"VERBITY2","VERBITY2 REVERB",FROST_LIB_VERBITY2,FROST_CATEGORY_REVERB)     M(FROST_DUCKVERB,"DUCKVERB","DUCKING REVERB",FROST_LIB_DUCKVERB,FROST_CATEGORY_REVERB) M(FROST_CLEARCOAT,"CLEARCOAT","CLEARCOAT ROOM",FROST_LIB_CLEARCOAT,FROST_CATEGORY_REVERB) M(FROST_CLIPPER,"CLIPPER","CLIPPER DIST",FROST_LIB_CLIPPER,FROST_CATEGORY_DISTORTION) M(FROST_DOUBLER,"DOUBLER","GUITAR DOUBLER",FROST_LIB_DOUBLER,FROST_CATEGORY_MODULATION) M(FROST_LINESEL,"LINESEL","LINE SELECTOR",FROST_LIB_LINESEL,FROST_CATEGORY_UTILITY) M(FROST_RAINSEL,"RAINSEL","RAIN SELECTOR",FROST_LIB_RAINSEL,FROST_CATEGORY_UTILITY) M(FROST_DUALECHO,"DUALECHO","DUAL ECHO",FROST_LIB_DUALECHO,FROST_CATEGORY_DELAY) M(FROST_OCTAVIA,"OCTAVIA","OCTAVE UP FUZZ",FROST_LIB_OCTAVIA,FROST_CATEGORY_DISTORTION) M(FROST_SLICER,"SLICER","PATTERN SLICER",FROST_LIB_SLICER,FROST_CATEGORY_MODULATION) M(FROST_OPTO,"OPTO","OPTICAL COMPRESSOR",FROST_LIB_OPTO,FROST_CATEGORY_DYNAMICS)     M(FROST_SPLIT,"SPLIT","TWO AMP SPLIT",FROST_LIB_SPLIT,FROST_CATEGORY_UTILITY)     M(FROST_BASSAMP,"BASSAMP","BASS PREAMP",FROST_LIB_BASSAMP,FROST_CATEGORY_AMP)     M(FROST_SUBOCT,"SUBOCT","ANALOG SUB OCTAVE",FROST_LIB_SUBOCT,FROST_CATEGORY_PITCH)     M(FROST_BASSWAH,"BASSWAH","BASS ENVELOPE FILTER",FROST_LIB_BASSWAH,FROST_CATEGORY_MODULATION)     M(FROST_TIMMY,"CLEARDRV","TRANSPARENT OD",FROST_LIB_TIMMY,FROST_CATEGORY_OVERDRIVE)     M(FROST_DEESS,"DEESS","DE-ESSER",FROST_LIB_DEESS,FROST_CATEGORY_DYNAMICS)     M(FROST_EXCITER,"EXCITER","AIR EXCITER",FROST_LIB_EXCITER,FROST_CATEGORY_DYNAMICS)     M(FROST_STUTTER,"STUTTER","KILL STUTTER",FROST_LIB_STUTTER,FROST_CATEGORY_MODULATION)     M(FROST_TAPESTOP,"TAPESTOP","TAPE STOP",FROST_LIB_TAPESTOP,FROST_CATEGORY_MODULATION)     M(FROST_GLITCH,"GLITCH","MICRO LOOP GLITCH",FROST_LIB_GLITCH,FROST_CATEGORY_MODULATION)     M(FROST_FRACTURE,"FRACTURE","FRACTURE FOLDER",FROST_LIB_FRACTURE,FROST_CATEGORY_DISTORTION)     M(FROST_AUTOPAN,"AUTOPAN","AUTO PANNER",FROST_LIB_AUTOPAN,FROST_CATEGORY_MODULATION)     M(FROST_PITCHDLY,"PITCHDLY","PITCH DELAY",FROST_LIB_PITCHDLY,FROST_CATEGORY_DELAY)     M(FROST_RICOCHET,"RICOCHET","PITCH DIVE",FROST_LIB_RICOCHET,FROST_CATEGORY_MODULATION)     M(FROST_FILTRAMP,"FILTRAMP","FILTER RAMP",FROST_LIB_FILTRAMP,FROST_CATEGORY_MODULATION)     M(FROST_HAVOC,"HAVOC","FEEDBACK HAVOC",FROST_LIB_HAVOC,FROST_CATEGORY_MODULATION)     M(FROST_BASSDRV,"BASSDRV","BASS DRIVE",FROST_LIB_BASSDRV,FROST_CATEGORY_OVERDRIVE)     M(FROST_FREQOUT,"FREQOUT","HARMONIC FEEDBACK",FROST_LIB_FREQOUT,FROST_CATEGORY_PITCH)     M(FROST_POINT,"POINT","PICK SHAPER",FROST_LIB_POINT,FROST_CATEGORY_DYNAMICS)     M(FROST_GATELOPE,"GATELOPE","FILTER GATE",FROST_LIB_GATELOPE,FROST_CATEGORY_DYNAMICS)     M(FROST_POWERSAG,"POWERSAG","POWER SAG",FROST_LIB_POWERSAG,FROST_CATEGORY_DYNAMICS)     M(FROST_NASTY,"NASTY","NASTY PITCH",FROST_LIB_NASTY,FROST_CATEGORY_PITCH)     M(FROST_ENSEMBLE,"ENSEMBLE","CHORUS ENSEMBLE",FROST_LIB_ENSEMBLE,FROST_CATEGORY_MODULATION)     M(FROST_FLUTTER,"FLUTTER","TAPE FLUTTER",FROST_LIB_FLUTTER,FROST_CATEGORY_MODULATION)     M(FROST_FORMANT,"FORMANT","VOWEL FORMANT FILTER",FROST_LIB_FORMANT,FROST_CATEGORY_MODULATION) M(FROST_ANTDLY,"ANTDLY","ANT DELAY",FROST_LIB_ANTDLY,FROST_CATEGORY_DELAY) M(FROST_STEPS,"STEPS","STEP FILTER",FROST_LIB_STEPS,FROST_CATEGORY_MODULATION) M(FROST_SYNTH,"SYNTH","MONO SYNTH",FROST_LIB_SYNTH,FROST_CATEGORY_PITCH) M(FROST_WHAMMY,"WHAMMY","PEDAL PITCH",FROST_LIB_WHAMMY,FROST_CATEGORY_PITCH) M(FROST_GRAIN,"GRAIN","GRANULAR DELAY",FROST_LIB_GRAIN,FROST_CATEGORY_DELAY) M(FROST_PAD,"PAD","SYNTH PAD",FROST_LIB_PAD,FROST_CATEGORY_REVERB) M(FROST_HARMNY,"HARMNY","HARMONIZER",FROST_LIB_HARMNY,FROST_CATEGORY_PITCH) M(FROST_BASSEQ,"BASSEQ","BASS GRAPHIC EQ",FROST_LIB_BASSEQ,FROST_CATEGORY_DYNAMICS)

static inline unsigned frost_type_category(unsigned type)
{
    switch(type){
    case FROST_OVERDRIVE:return FROST_CATEGORY_OVERDRIVE;
    case FROST_DELAY:return FROST_CATEGORY_DELAY;
    case FROST_REVERB:return FROST_CATEGORY_REVERB;
    case FROST_CHORUS:case FROST_FLANGER:return FROST_CATEGORY_MODULATION;
    case FROST_GAIN:case FROST_GATE:case FROST_EQ:case FROST_IR:case FROST_EMPTY:return FROST_CATEGORY_UTILITY;
    default:break;
    }
#define FROST_LIB_CATEGORY_CASE(id,short_name,title,LIST,category) case id:return category;
    switch(type){FROST_LIBRARY_MODELS(FROST_LIB_CATEGORY_CASE) default:break;}
#undef FROST_LIB_CATEGORY_CASE
    return FROST_CATEGORY_UTILITY;
}
#endif
