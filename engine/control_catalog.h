#ifndef FROST_CONTROL_CATALOG_H
#define FROST_CONTROL_CATALOG_H
#include "metadata.h"
#include "human_controls.h"
#include "library.h"
/* Shared UI catalog. Each parameter array has exactly count entries. */
typedef struct {
    const char *short_name,*name;
    unsigned count;
    const FrostControlParameter *p;
    const FrostParameter *dsp;
} FrostControlEffect;
static const FrostControlEffect frost_control_effects[FROST_EFFECTS]={
    {FROST_GAIN_NAME,FROST_GAIN_TITLE,FROST_GAIN_PARAMETER_COUNT,
        (const FrostControlParameter[])FROST_HUMAN_GAIN,(const FrostParameter[]){FROST_GAIN_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_GATE_NAME,FROST_GATE_TITLE,FROST_GATE_PARAMETER_COUNT,
        (const FrostControlParameter[])FROST_HUMAN_GATE,(const FrostParameter[]){FROST_GATE_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_EQ_NAME,FROST_EQ_TITLE,FROST_EQ_PARAMETER_COUNT,
        (const FrostControlParameter[])FROST_HUMAN_EQ,(const FrostParameter[]){FROST_EQ_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_IR_NAME,FROST_IR_TITLE,FROST_IR_PARAMETER_COUNT,
        (const FrostControlParameter[])FROST_HUMAN_IR,(const FrostParameter[]){FROST_IR_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_OVERDRIVE_NAME,FROST_OVERDRIVE_TITLE,FROST_OVERDRIVE_PARAMETER_COUNT,
        (const FrostControlParameter[])FROST_HUMAN_OVERDRIVE,(const FrostParameter[]){FROST_OVERDRIVE_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_DELAY_NAME,FROST_DELAY_TITLE,FROST_DELAY_PARAMETER_COUNT,
        (const FrostControlParameter[])FROST_HUMAN_DELAY,(const FrostParameter[]){FROST_DELAY_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_CHORUS_NAME,FROST_CHORUS_TITLE,FROST_CHORUS_PARAMETER_COUNT,
        (const FrostControlParameter[])FROST_HUMAN_CHORUS,(const FrostParameter[]){FROST_CHORUS_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_FLANGER_NAME,FROST_FLANGER_TITLE,FROST_FLANGER_PARAMETER_COUNT,
        (const FrostControlParameter[])FROST_HUMAN_FLANGER,(const FrostParameter[]){FROST_FLANGER_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_REVERB_NAME,FROST_REVERB_TITLE,FROST_REVERB_PARAMETER_COUNT,
        (const FrostControlParameter[])FROST_HUMAN_REVERB,(const FrostParameter[]){FROST_REVERB_PARAMETERS(FROST_PARAMETER_DSP)}},
#define FROST_LIB_CONTROL_ENTRY(id,short_name,title,LIST,category) \
    {short_name,title,FROST_LIB_COUNT(LIST), \
        (const FrostControlParameter[]){LIST(FROST_LIB_CONTROL)}, \
        (const FrostParameter[]){LIST(FROST_LIB_DSP)}},
    FROST_LIBRARY_MODELS(FROST_LIB_CONTROL_ENTRY)
#undef FROST_LIB_CONTROL_ENTRY
};
static const FrostControlEffect frost_empty_control={"EMPTY","EMPTY SLOT",0,0,0};
static inline const FrostControlEffect *frost_control_find(unsigned type)
{return type<FROST_EFFECTS?&frost_control_effects[type]:type==FROST_EMPTY?&frost_empty_control:0;}
/* Category-then-model picker order. Original generic types stay selectable
 * (listed last in their category) so existing presets/routes keep working. */
#ifndef FROST_NATIVE_48K
static const unsigned char frost_picker_types[]={
    FROST_TS,FROST_BD2,FROST_KLON,FROST_BLUESBREAKER,FROST_OCD,FROST_SD1,FROST_TIMMY,FROST_OVERDRIVE,FROST_TREBLE_BOOST,FROST_TAPESAT,FROST_BASSDRV,
    FROST_DS1,FROST_RAT,FROST_DISTPLUS,FROST_MT2,FROST_HM2,FROST_VINTAGE_FUZZ,FROST_MUFF,FROST_FZ2,FROST_CRUSHER,FROST_CLIPPER,FROST_OCTAVIA,FROST_FRACTURE,
    FROST_DD3,FROST_DM2,FROST_DELAY,FROST_TAPE,FROST_PINGPONG,FROST_DUALECHO,FROST_PITCHDLY,FROST_ANTDLY,FROST_GRAIN,
    FROST_RV6,FROST_SPRING,FROST_REVERB,FROST_SHIMMER,FROST_FREEZE,FROST_PAD,FROST_REVERSE,FROST_LOFI,FROST_VERBITY2,FROST_DUCKVERB,FROST_CLEARCOAT,
    FROST_PHASE90,FROST_CE2,FROST_MISTRESS,FROST_M117,FROST_UNIVIBE,FROST_VB2,FROST_TR2,FROST_HARMTREM,FROST_ROTARY,FROST_RINGMOD,FROST_CHORUS,FROST_FLANGER,FROST_AUTOWAH,FROST_BASSWAH,FROST_WAH,FROST_FOXX,FROST_DOUBLER,FROST_SLICER,FROST_AUTOPAN,FROST_STUTTER,FROST_TAPESTOP,FROST_GLITCH,FROST_RICOCHET,FROST_FILTRAMP,FROST_FORMANT,FROST_STEPS,FROST_HAVOC,FROST_ENSEMBLE,FROST_FLUTTER,
    FROST_DYNACOMP,FROST_COMPPLUS,FROST_GE9,FROST_CALI_EQ,FROST_BASSEQ,FROST_NS2,FROST_NS1X,FROST_MULTIBAND,FROST_SWELL,FROST_OPTO,FROST_DEESS,FROST_EXCITER,FROST_POINT,FROST_GATELOPE,FROST_POWERSAG,
    FROST_GAIN,FROST_GATE,FROST_EQ,FROST_IR,FROST_EMPTY,FROST_HLPF,FROST_ACOUSTIC,FROST_LINESEL,FROST_RAINSEL,FROST_SPLIT,
    FROST_DELUXE,FROST_TWIN,FROST_AC30,FROST_JC120,FROST_JCM800,FROST_RECTIFIER,FROST_5150,FROST_SL100,FROST_BASSAMP,FROST_FCM,
    FROST_DROP,FROST_POG,FROST_BASS,FROST_SUBOCT,FROST_FREQOUT,FROST_NASTY,FROST_SYNTH,FROST_WHAMMY,FROST_HARMNY};
static const unsigned char frost_picker_start[FROST_CATEGORIES+1]={0,11,23,32,43,72,87,97,107,116};
#else
static const unsigned char frost_picker_types[]={   /* 48 kHz native NAM build: the retuned effects only */
    FROST_TS,FROST_DELAY,FROST_RV6,FROST_REVERB,FROST_CHORUS,FROST_AUTOWAH,FROST_DYNACOMP,FROST_GATE,FROST_EQ,FROST_IR,FROST_EMPTY,FROST_FCM};
static const unsigned char frost_picker_start[FROST_CATEGORIES+1]={0,1,1,2,4,6,7,11,12,12};
#endif
static const char *const frost_category_names[FROST_CATEGORIES]={
    "OVERDRIVE","DISTORTION","DELAY","REVERB","MODULATION","DYNAMICS / EQ","UTILITY / CAB","AMP / CAPTURE","PITCH"};
/* RGB888 of the generated website catalog: the same colours as the pedal's screen (frost_screen_rgb in
 * firmware/controller/slot_editor.h), so a block has one colour on the pedal and on the website. */
static const unsigned long frost_category_rgb[FROST_CATEGORIES]={
    0xFFAE1F,0xFF6A2B,0x1FD6C2,0x9C7BFF,0xF25CCB,0x3D8EFF,0xA9B6CC,0xFF4545,0xB8DC2E};
/* UI mapping only. DSP floats retain their original precise values until an
 * actual knob edit; displaying or bypassing must never quantize a snapshot. */
static inline float frost_control_to_dsp(unsigned type,unsigned p,int knob)
{
    const FrostControlEffect *d=frost_control_find(type);const FrostControlParameter *c;
    float t,value;
    if(!d || p>=d->count)return 0.0f;
    c=&d->p[p];if(knob<c->minimum)knob=c->minimum;if(knob>c->maximum)knob=c->maximum;
    /* Appended models store human units directly: exact, invertible. */
    if(type>=FROST_LEGACY_EFFECTS)return (float)knob/(float)c->scale;
    if(type==FROST_GATE)return frost_gate_knob[knob];
    if(type==FROST_DELAY && p==0)return (float)knob;
    if(type==FROST_IR && p)return (float)knob;       /* LOW/HIGH CUT: Hz */
    if((type==FROST_CHORUS || type==FROST_FLANGER) && p==0)return (float)knob/100.0f;
    t=(float)(knob-c->minimum)/(float)(c->maximum-c->minimum);
    if(type==FROST_REVERB && p==1)t=1.0f-t; /* tone clockwise = brighter */
    value=d->dsp[p].minimum+t*(d->dsp[p].maximum-d->dsp[p].minimum);
    if(value<d->dsp[p].minimum)value=d->dsp[p].minimum;
    if(value>d->dsp[p].maximum)value=d->dsp[p].maximum;
    return value;
}
static inline int frost_control_from_dsp(unsigned type,unsigned p,float value)
{
    const FrostControlEffect *d=frost_control_find(type);const FrostControlParameter *c;float t,x;
    if(!d || p>=d->count)return 0;
    c=&d->p[p];if(type==FROST_GATE)return frost_human_gate_value(value);
    /* HIGH CUT stored as 0 (older presets) or below 1 kHz is off: show 20000. */
    if(type==FROST_IR && p==2 && !(value>=1000.0f))return c->maximum;
    if(type>=FROST_LEGACY_EFFECTS || (type==FROST_IR && p)){
        x=value*(float)c->scale;
        if(!(x>c->minimum))return c->minimum;
        if(x>=c->maximum)return c->maximum;
        return (int)(x>=0.0f?x+.5f:x-.5f);
    }
    t=(value-d->dsp[p].minimum)/(d->dsp[p].maximum-d->dsp[p].minimum);
    if(type==FROST_REVERB && p==1)t=1.0f-t;
    x=(float)c->minimum+t*(float)(c->maximum-c->minimum);
    if(!(x>c->minimum))return c->minimum;
    if(x>=c->maximum)return c->maximum;
    return (int)(x>=0.0f?x+.5f:x-.5f);
}
/* Contextual hints for appended models; NULL falls back to generic text. */
static inline const char *frost_library_hint(unsigned type,unsigned p)
{
    const FrostControlEffect *d=frost_control_find(type);const char *name;
    if(!d || p>=d->count)return 0;name=d->p[p].name;
#define FROST_IS(a) (name[0]==(a)[0] && name[1]==(a)[1] && name[2]==(a)[2])
    if(FROST_IS("TAI") && name[3]=='L' && !name[4])return "ON: RINGS OUT WHEN OFF";   /* beta.10 */
    if(FROST_IS("INS") && name[3]=='T' && name[4]=='R' && !name[5])return "BASS: LOWS CLEAN, FX ON TOP";   /* INSTR (BASS mode) */
    if(type==FROST_RAT && p==1)return "CW BRIGHTER: RAT REVERSED";
    if(type==FROST_RAT && p==3)return "DIRTY: EARLIER, SQUASHED";
    if(type==FROST_BLUESBREAKER && p==3)return "DIST: HARD CLIP AFTER";
    if(type==FROST_DD3 && p==3)return "FREEZE LOOP OF LAST TIME";
    if(type==FROST_DD3 && p==4)return "HOLD = MOMENTARY FOOT";
    if(type==FROST_VB2 && p==3)return "UNLATCH: ON WHILE HELD";
    if(type==FROST_VB2 && p==2)return "TIME TO FULL DEPTH";
    if(type==FROST_NS2 && p==2)return "MUTE: BLOCK ON = SILENCE";
    if(type==FROST_NS2 && p==1)return "HIGHER = SLOWER RELEASE";
    if(type==FROST_MISTRESS && p==3)return "ON: RANGE IS MANUAL SWEEP";
    if(type==FROST_MISTRESS && p==2)return "FEEDBACK / RESONANCE";
    if(type==FROST_M117 && p==3)return "FEEDBACK / RESONANCE";
    if(type==FROST_RV6 && p==3)return "MODE CHANGE RESTARTS TAIL";
    if(type==FROST_OCD && p==3)return "HP: MORE GAIN AND MIDS";
    if(type==FROST_TS && p==3)return "TS9: HOTTER BRIGHTER OUT";
    if(type==FROST_PHASE90 && p==1)return "BLOCK ADDS FEEDBACK";
    if(type==FROST_UNIVIBE && p==2)return "VIBRATO = WET ONLY";
    if(type==FROST_COMPPLUS && p==4)return "SINGLE / HUMBKR / BASS";
    if(type==FROST_POG)return p==0?"DRY LEVEL":p==1?"SUB OCTAVE / EXPERIMENTAL":"OCTAVE UP / EXPERIMENTAL";
    if(type==FROST_DROP)return p==0?"DOWN BY HALF STEPS":"100 = DROPPED ONLY";
    if(type==FROST_HLPF)return p==0?"HP CUTOFF HZ":p==1?"HP Q (0.71 = BUTTERWORTH)":p==2?"LP CUTOFF HZ":p==3?"LP Q (0.71 = BUTTERWORTH)":p==4?"HP DB PER OCTAVE":"LP DB PER OCTAVE";
    if(type==FROST_LOWPASS)return p==0?"CUTOFF FREQUENCY HZ (DEPRECATED)":p==1?"0.71 = BUTTERWORTH":"DB PER OCTAVE";
    if(type==FROST_MULTIBAND)return p<3?"250 / 2500 HZ CROSSOVERS":p==3?"1 = NO COMPRESSION":p==4?"ATTACK TIME MS":p==5?"RELEASE TIME MS":p==6?"0 DRY / 100 COMPRESSED":"50 = UNITY";
    if(type==FROST_NS1X)return p==2?"MAXIMUM NOISE ATTENUATION":p==3?"FROST MULTIBAND / NOT MDP":"HIGHER = MORE SUPPRESSION";
    if(type==FROST_AUTOWAH)return p==6?"TEMPO MODE RATE HZ":p==4 || p==5?"HUMAN MODE VOWEL":p==2?"ENVELOPE RELEASE MS":p==7?"0 DRY / 100 WAH":"ENVELOPE DRIVEN WAH";
    if(type==FROST_FOXX)return p==3?"NUMBER OF PHASE STAGES":p==4?"FIXED POSITION IN MANUAL":"VINTAGE FOOT PHASER STYLE";
    if(type==FROST_SL100)return p==0?"CHANNEL / BRT = BRIGHT CAP":p==1?"PREAMP DRIVE":p==5?"UPPER AMP RESPONSE":p==6?"POWER DRIVE AND VOLUME":p==7?"OUTPUT LEVEL":"TONE STACK";
    if(type==FROST_PINGPONG)return p==0?"TIME BETWEEN ECHOES MS":p==3?"STEREO SPREAD / MONO OUT = DELAY":p==4?"ECHOES RING OUT WHEN OFF":"ECHOES ALTERNATE L / R";
    if(type==FROST_TAPE)return p==3?"WOW AND FLUTTER DEPTH":p==4?"HIGHER = DARKER REPEATS":p==5?"RECORDING SATURATION":p==0?"DELAY TIME MS":p==7?"STD: DARKER, HALF THE DSP":"MONO TAPE ECHO";
    if(type==FROST_TREBLE_BOOST && p==1)return "HIGHER = MORE BASS CUT";
    if(type==FROST_ROTARY)return p==0?"ROTOR SPEED / GLIDES":p==2?"0 DRUM / 100 HORN":p==1?"MODULATION DEPTH":"50 = UNITY / NOMINAL";
    if(type==FROST_RINGMOD && p==0)return "CARRIER FREQUENCY HZ";
    if(type==FROST_CRUSHER)return p==0?"FEWER = HARSHER":p==1?"SAMPLE RATE KHZ":"0 DRY / 100 CRUSHED";
    if(type==FROST_MUFF && p==1)return "MIDDLE = SCOOPED MIDS";
    if(type==FROST_SD1 && p==0)return "ASYMMETRIC CLIPPING";
    if(type==FROST_MT2)return p==0?"HIGH GAIN DISTORTION":p==3?"MIDDLE CENTRE HZ":p==5?"50 = UNITY / NOMINAL":"ACTIVE EQ DB / 0 = FLAT";
    if(type==FROST_HM2)return p==1 || p==2?"50 FLAT / 100 + 100 = SAW":p==0?"HIGH GAIN DISTORTION":"50 = UNITY / NOMINAL";
    if(type==FROST_PAD)return p==0?"HOLDS WHAT YOU PLAY":p==1?"FADE IN 10 MS .. 2 S":p==2?"FADE OUT 20 MS .. 4 S":p==3?"HIGHER = BRIGHTER PAD":p==4?"PAD OVER THE DRY GUITAR":p==5?"FOOTSWITCH: LATCH / HOLD":p==6?"NEW PAD KEEPS THE OLD ONE":p==7?"EACH NOTE MAKES A NEW PAD":p==8?"FILTER SWEEP DEPTH":"SWEEP 0.05 .. 5 HZ";
    if(type==FROST_FREEZE)return p==0?"HOLDS WHAT YOU PLAY":p==1?"FADE IN 10 MS .. 2 S":p==2?"FADE OUT 20 MS .. 4 S":p==3?"HIGHER = BRIGHTER PAD":p==4?"PAD OVER THE DRY GUITAR":p==5?"FOOTSWITCH: LATCH / HOLD":"NEW PAD KEEPS THE OLD ONE";
    if(type==FROST_OCTAVIA)return p==0?"GAIN INTO THE FUZZ":p==1?"0 PLAIN FUZZ / 100 OCTAVE UP":p==2?"HIGHER = BRIGHTER":"50 = UNITY";
    if(type==FROST_SLICER)return p==0?"WHICH SIXTEENTHS SOUND":p==1?"BEATS A SECOND / 2 = 120 BPM":p==2?"100 = SILENCE BETWEEN":p==3?"0 CHOPPER / 100 SOFT PULSE":"STEREO: PULSES SWAP SIDES";
    if(type==FROST_OPTO)return p==0?"HIGHER = MORE SQUASH":p==1?"LEVEL AFTER COMPRESSING DB":p==2?"0 DRY / 100 COMPRESSED":"TUBE COLOUR / 0 = CLEAN";
    if(type==FROST_BASSAMP)return p==0?"GAIN INTO THE PREAMP":p==1?"0 CLEAN DI / 100 PREAMP":p==2?"LOW SHELF 80 HZ 50 = FLAT":p==3?"PEAK 500 HZ 50 = FLAT":p==4?"HIGH SHELF 3.2 KHZ 50 = FLAT":"50 = UNITY";
    if(type==FROST_SUBOCT)return p==0?"CLEAN BASS LEVEL":p==1?"ONE OCTAVE DOWN LEVEL":p==2?"TWO OCTAVES DOWN LEVEL":"0 ROUND SUB / 100 SQUARE";
    if(type==FROST_BASSWAH)return p==0?"HOW FAR THE FILTER OPENS":p==1?"FILTER AT REST HZ":p==2?"PEAK, NEVER SELF-OSCILLATES":p==3?"ENVELOPE RELEASE MS":"0 DRY / 100 FILTER";
    if(type==FROST_TIMMY)return p==0?"GAIN INTO THE CLIPPER":p==1?"LOW-END WEIGHT":p==2?"TOP FROM 1.2 KHZ":p==3?"50 = UNITY":"CLEAR / ASYM EVEN / RAY";
    if(type==FROST_DEESS)return p==0?"ESS BAND 4..10 KHZ":p==1?"100 = MOST SENSITIVE":p==2?"HOW MUCH IT CUTS":"SPLIT: ESS ONLY / WIDE: ALL";
    if(type==FROST_EXCITER)return p==0?"WHERE THE AIR BAND STARTS":p==1?"HARMONICS INTO THE CLIPPER":p==2?"0 DRY / 100 HARMONICS":"AIR SOFT / CRISP BRIGHTER";
    if(type==FROST_STUTTER)return p==0?"CUTS WHILE ON":p==1?"2 .. 32 CUTS A SECOND":p==2?"0 KILLSWITCH / 100 OPEN":p==3?"0 SHARP / 100 SOFT EDGES":p==4?"RATE STEADY / RISES / FALLS":"BYPASS / LATCH / WHILE HELD";
    if(type==FROST_TAPESTOP)return p==0?"BRAKES WHILE ON":p==1?"TIME TO A FULL STOP":p==2?"SPIN UP, UNDER 40 = AT ONCE":p==3?"HOW DARK AS IT SLOWS":p==4?"PLATTER OR EVEN BRAKING":"BYPASS / LATCH / WHILE HELD";
    if(type==FROST_GLITCH)return p==0?"LOOPS WHILE ON":p==1?"LENGTH OF THE LOOP":p==2?"0 LOW / 50 SAME / 100 HIGH":p==3?"THE LOOP WANDERS":p==4?"0 DRY / 100 LOOP ONLY":"BYPASS / LATCH / WHILE HELD";
    if(type==FROST_FRACTURE)return p==0?"GAIN INTO THE FOLDER":p==1?"MORE STAGES = HARSHER FOLDS":p==2?"WHERE THE WAVE FOLDS BACK":p==3?"HIGHER = BRIGHTER":p==4?"0 DRY / 100 FOLDED":"50 = UNITY";
    if(type==FROST_FREQOUT)return p==0?"HARMONIC LEVEL AND DRIVE":p==1?"SWELL TIME 40 MS .. 1.8 S":p==2?"WHICH HARMONIC SINGS":"OFF: HARMONIC ONLY (EBOW)";
    if(type==FROST_POINT)return p==0?"0 FLAT / + MORE PICK / - LESS":p==1?"PAST 40 IT FOLLOWS THE WAVE":"50 = UNITY";
    if(type==FROST_GATELOPE)return p==0?"10 = -60 DB / 50 = -18 DB":p==1?"HOW LONG THE TOP HOLDS":p==2?"HOW LONG THE BOTTOM HOLDS":p==3?"0 FAST / HIGHER = SOFTER OPEN":"0 DRY / 100 GATED";
    if(type==FROST_POWERSAG)return p==0?"SHORT CHEWS / LONG SAGS":p==1?"0 DRY / - ONLY WHAT IT TOOK":"50 = UNITY";
    if(type==FROST_BASSDRV)return p==0?"TOP BAND, DRIVEN HARD PAST 80":p==1?"HIGH BAND DRIVE":p==2?"MID BAND DRIVE":p==3?"LOW BAND DRIVE":p==4?"ALL BANDS INTO THE LAST CLIP":"50 = AS THE ORIGINAL";
    if(type==FROST_ANTDLY)return p==0?"40 .. 165 MS, AFTER SHIMMER TOO":p==1?"HOW LOUD THE SLAP":p==2?"0 ONE SLAP / 100 A FEW":"HIGHER = BRIGHTER SLAP";
    if(type==FROST_PITCHDLY)return p==0?"35 MS .. 743 MS":p==1?"REPEATS, PAST 70 IT GROWLS":p==2?"FILTER IN THE REPEATS":p==3?"0 WIDE / 100 RESONANT":p==4?"50 NONE, 86 OCT UP, 24 DOWN, <14 REVERSE":"50 FULL DRY AND FULL WET";
    if(type==FROST_AUTOPAN)return p==0?"PAN CYCLES A SECOND":p==1?"HOW FAR IT SWINGS":p==2?"0 PAN / 50 SWIRL / 100 TREMOLO":"0 STEADY / 100 WANDERING SPEED";
    if(type==FROST_RICOCHET)return p==0?"WHERE THE PITCH GOES":p==1?"TIME TO GET THERE":p==2?"TIME TO COME BACK":p==3?"0 DRY / 100 BENT":p==4?"BENDS WHILE ON":"BYPASS / LATCH / WHILE HELD";
    if(type==FROST_FILTRAMP)return p==0?"WHERE THE SWEEP ENDS":p==1?"HOW SHARP THE PEAK":p==2?"TIME OF THE SWEEP":p==3?"BAND / LOW / HIGH":p==4?"SWEEPS WHILE ON":"BYPASS / LATCH / WHILE HELD";
    if(type==FROST_NASTY)return p==0?"SEMITONES UP OR DOWN":p==1?"+/-100 = +/-1 OCTAVE":p==2?"0 SMOOTH / 100 BUZZY":p==3?"EACH PASS SHIFTS AGAIN":p==4?"0 DRY / 100 SHIFTED":"50 = UNITY";
    if(type==FROST_ENSEMBLE)return p==0?"50 = 0.9 HZ / 100 = 7 HZ":p==1?"HOW FAR THE VOICES SPREAD":"0 DRY / 100 VOICES ONLY";
    if(type==FROST_FLUTTER)return p==0?"HOW FAR THE TAPE WOBBLES":p==1?"RANDOM, UP TO THIS FAST":"0 DRY / 100 WOBBLE ONLY";
    if(type==FROST_GRAIN)return p==0?"HOW FAR BACK, TAP TEMPO":p==1?"LENGTH OF EACH GRAIN":p==2?"GRAINS AT ONCE":p==3?"SPEED OF EACH GRAIN":p==4?"% PLAYED BACKWARDS":p==5?"SCATTER THE START POINTS":p==6?"GRAINS PILE UP":p==7?"ECO 1 S / HQ 0.5 S":"0 DRY / 100 GRAINS ONLY";
    if(type==FROST_BASSEQ)return p==7?"OUTPUT LEVEL DB":"BAND GAIN DB / 0 = FLAT";
    if(type==FROST_HARMNY)return p==0?"THE SONG'S KEY":p==1?"THE SONG'S SCALE":p==2?"THE HARMONY NOTE":p==3?"HOW FAST IT FOLLOWS":p==4?"0 DRY / 100 HARMONY ONLY":"50 = UNITY";
    if(type==FROST_WHAMMY)return p==0?"THE SHIFT AT THE TOE":p==1?"HEEL NONE / TOE INTERVAL":p==2?"ON: EXPRESSION PEDAL":p==3?"DETUNE: UP TO 25 CENTS":p==4?"0 DRY / 100 SHIFTED":"50 = UNITY";
    if(type==FROST_SYNTH)return p==0?"SQR TRACKS INSTANTLY":p==1?"OCTAVES FROM THE NOTE":p==2?"FILTER AT REST":p==3?"HOW SHARP THE PEAK":p==4?"PICKING OPENS THE FILTER":p==5?"HOW LONG NOTES RING":p==6?"SLIDE BETWEEN NOTES":p==7?"0 DRY / 100 SYNTH ONLY":"50 = UNITY";
    if(type==FROST_STEPS)return p==0?"SIXTEENTHS IN THE PATTERN":p==1?"THE SHAPE OF THE STEPS":p==2?"BEATS A SECOND, TAP TEMPO":p==3?"CUTOFF AT THE LOWEST STEP":p==4?"0..5 OCTAVES ABOVE FREQ":p==5?"HOW SHARP THE PEAK":p==6?"SLIDE BETWEEN STEPS":p==7?"LOWPASS / BANDPASS":"0 DRY / 100 FILTER ONLY";
    if(type==FROST_FORMANT)return p==0?"A 0 / E 25 / I 50 / O 75 / U 100":p==1?"THE VOWEL IT GOES TO":p==2?"TIME TO GLIDE THERE":p==3?"HOW SHARP THE VOWELS":p==4?"GLIDES WHILE ON":p==5?"BYPASS / LATCH / WHILE HELD":p==6?"SEMITONES: MOUTH SIZE":p==7?"MORPH / ENGAGE / TOUCH":p==8?"0 DRY / 100 VOWEL ONLY":"50 = UNITY";
    if(type==FROST_HAVOC)return p==0?"LENGTH OF THE LOOP":p==1?"HOW WILD IT FEEDS BACK":p==2?"HIGHER = BRIGHTER WASH":p==3?"RING-OUT AFTER RELEASE":p==4?"RUNS AWAY WHILE ON":"BYPASS / LATCH / WHILE HELD";
    if(type==FROST_DUALECHO)return p==0?"ECHO A (LEFT), HQ UP TO 500 MS":p==1?"ECHO B (RIGHT), HQ UP TO 500 MS":p==2?"REPEATS OF ECHO A":p==3?"REPEATS OF ECHO B":p==4?"HIGHER = BRIGHTER REPEATS":p==5?"0 DRY / 100 ECHOES ONLY":p==6?"ON: ECHOES RING OUT WHEN OFF":"HQ: BRIGHTER, UP TO 500 MS";
    if(type==FROST_REVERSE)return p==0?"SWELL LENGTH, THEN IT STOPS":p==1?"0 GATED / 100 REVERSE SWELL":p==2?"0 DRY / 100 WASH ONLY":p==4?"HQ: DENSER, BRIGHTER WASH":"HIGHER = BRIGHTER WASH";
    if(type==FROST_LINESEL)return p==0?"ON: LEVEL INTO THE NEXT BLOCKS":"OFF: LEVEL STRAIGHT TO OUTPUT";
    if(type==FROST_SPLIT)return p==0?"THE BLOCKS BEFORE THIS ONE":p==1?"THE BLOCKS AFTER THIS ONE":"STEREO: A LEFT, B RIGHT";
    if(type==FROST_RAINSEL)return p==0?"CLEAN GUITAR / JOIN: PATH A":"EFFECTS BEFORE / JOIN: PATH B";   /* after a SPLIT it joins the paths */
    if(type==FROST_DOUBLER)return p==0?"0 TIGHT / 100 LOOSE TIMING":p==1?"HOW FAR THE PITCH WANDERS":p==2?"0 DRY / 50 BOTH / 100 DOUBLE":"STEREO: DRY LEFT, DOUBLE RIGHT";
    if(type==FROST_CLIPPER)return p==0?"GAIN INTO THE CLIPPER":p==1?"HIGHER = BRIGHTER":p==2?"50 = UNITY":"TANH SOFT / CLIP HARD / HEAVY";
    if(type==FROST_CLEARCOAT)return p==0?"ROOM SIZE: 96 SEATS .. 1541 HALL":p==1?"0 DRY / 100 WET":p==3?"HQ: FULL RATE, MORE DSP":"TAIL RINGS OUT WHEN OFF";
    if(type==FROST_VERBITY2)return p==0?"ROOM SIZE":p==1?"HOW LONG THE TAIL RINGS":p==2?"HIGHER = BRIGHTER TAIL":p==3?"0 DRY / 100 WET":p==4?"TAIL RINGS OUT WHEN OFF":"STD: LIGHTER DSP / HQ: FULL RATE";
    if(type==FROST_DUCKVERB)return p==0?"HOW LONG THE HALL RINGS":p==1?"HIGHER = BRIGHTER TAIL":p==2?"WET DROPS WHILE YOU PLAY":p==3?"HOW SLOWLY IT BLOOMS BACK":p==4?"0 DRY / 100 WET":"TAIL RINGS OUT WHEN OFF";
    if(type==FROST_LOFI)return p==0?"HOW LONG THE TAIL RINGS":p==1?"WOW, FLUTTER, SATURATION, HISS":p==2?"DARK CASSETTE .. WARM TAPE":p==3?"0 DRY / 100 WET":p==4?"ROOM SIZE":p==6?"HQ: FULL TANK, MORE DSP":"TAIL RINGS OUT WHEN OFF";
    if(type==FROST_TAPESAT)return p==0?"RECORD GAIN / MORE SATURATION":p==1?"0 = WARMER / 100 = SYMMETRIC":p==2?"GAP LOSS / HIGHER = BRIGHTER":p==3?"0 DRY / 100 TAPE":"50 = UNITY / NOMINAL";
    if(type==FROST_SHIMMER)return p==0?"HOW LONG THE TAIL RINGS":p==1?"OCTAVE UP / CLOUD: MOVEMENT":p==3?"HIGHER = BRIGHTER TAIL":p==4?"ROOM SIZE":p==5?"TAIL RINGS OUT WHEN OFF":p==6?"HQ: STEADIER, CLEANER OCTAVE":p==7?"NO OCTAVE: A SOFT, DRIFTING WASH":"THE TAIL CLIMBS AN OCTAVE";
    if(type==FROST_WAH)return p==0?"HEEL 0 / TOE 100":p==1?"RESONANCE / 50 = CLASSIC":p==2?"50 = UNITY / NOMINAL":"ON = EXPRESSION PEDAL CC 11";
    if(type==FROST_BASS)return p==0?"OCTAVE DOWN / SINGLE NOTES":p==1?"GUITAR / 0 = BASS ONLY":p==2?"DARK TO BRIGHT":"50 = UNITY / NOMINAL";
    if(type==FROST_FZ2)return p==4?"BOOST / I CLASSIC / II SCOOPED":p==1 || p==2?"50 = FLAT":p==3?"50 = UNITY / NOMINAL":"FUZZ OR BOOST GAIN";
    if(type==FROST_GAIN)return p==0?"-24 DB CUT .. +24 DB BOOST":"TREBLE LIFT";
    if(type==FROST_BOOST)return p==0?"CLEAN GAIN DB (DEPRECATED)":"TREBLE LIFT";
    if(type==FROST_SWELL)return p==0?"FADE-IN TIME MS":p==1?"HIGHER = QUIETER NOTES SWELL":"50 = UNITY / NOMINAL";
    if(type==FROST_ACOUSTIC)return p==0?"BODY RESONANCE":p==1?"PICK ATTACK / UPPER HARMONICS":p==2?"BODY MODEL / CLEAN INPUT":p==3?"0 DRY / 100 ACOUSTIC":"50 = UNITY / NOMINAL";
    if(type>=FROST_DELUXE && type<=FROST_5150)return p==0?"PREAMP DRIVE":p==4?(type==FROST_AC30?"HIGHER = DARKER POWER TONE":"UPPER AMP RESPONSE"):p==5?"POWER DRIVE AND VOLUME":p==6?"OUTPUT TRIM / 50 = NOMINAL":"AMP HEAD ONLY / ADD IR CAB";
    if(type==FROST_GE9)return p==9?"OUTPUT LEVEL DB":"BAND GAIN DB / 0 = FLAT";
    if(type==FROST_CALI_EQ)return p==5?"OUTPUT LEVEL DB":"BAND GAIN DB / 0 = FLAT";
    if(type==FROST_FCM)return p==0?"CAPTURE SLOT / 0 = DEFAULT":p==1?"INPUT DRIVE DB / 0 = AS CAPTURED":"50 = UNITY / APPROX OF NAM";
    if(FROST_IS("TIM") || (FROST_IS("RAT") && d->p[p].unit[0]=='M'))return "DELAY TIME IN MS";
    if(d->p[p].unit[0]=='H')return "SPEED IN HZ";
    if(FROST_IS("LEV") || FROST_IS("VOL") || FROST_IS("OUT"))return "50 = UNITY / NOMINAL";
    if(FROST_IS("E.L") || FROST_IS("ECH"))return "EFFECT LEVEL / DRY STAYS";
    if(FROST_IS("MIX"))return "0 DRY / HIGHER ADDS WET";
    if(FROST_IS("TON") || FROST_IS("TRE") || FROST_IS("FIL"))return "HIGHER = BRIGHTER";
    if(FROST_IS("F.B") || (FROST_IS("INT") && type==FROST_DM2))return "HIGHER = MORE REPEATS";
    if(FROST_IS("DRI") || FROST_IS("GAI") || FROST_IS("DIS"))return "HIGHER = MORE DRIVE";
    if(FROST_IS("SUS") || FROST_IS("SEN"))return "HIGHER = MORE SQUASH";
    if(FROST_IS("BLE"))return "0 DRY / 100 COMPRESSED";
    if(FROST_IS("THR"))return "HIGHER = MORE SUPPRESSION";
    if(FROST_IS("WAV"))return "0 TRIANGLE / 100 SQUARE";
    if(FROST_IS("DEP") || FROST_IS("WID") || FROST_IS("RAN") || FROST_IS("INT"))return "HIGHER = DEEPER";
    if(FROST_IS("MAN"))return "SWEEP CENTRE POSITION";
    if(FROST_IS("REG"))return "FEEDBACK / RESONANCE";
    if(FROST_IS("DWE"))return "SEND INTO SPRINGS";
    return "PRESS TO CONFIRM";
#undef FROST_IS
}
static inline const char *frost_control_hint(unsigned type,unsigned p)
{
    if(type>=FROST_LEGACY_EFFECTS && type<FROST_EFFECTS)return frost_library_hint(type,p);
    if(type==FROST_GAIN)return "25 = UNITY GAIN";
    if(type==FROST_GATE)return "HIGHER = MORE GATING";
    if(type==FROST_EQ)return "50 = FLAT BAND LEVEL";
    if(type==FROST_IR || (type==FROST_OVERDRIVE && p==2))return "50 = UNITY VOLUME";
    if(type==FROST_OVERDRIVE)return p==0?"HIGHER = MORE DRIVE":"HIGHER = BRIGHTER";
    if((type==FROST_DELAY || type==FROST_CHORUS || type==FROST_REVERB) && p==2)return "0 DRY / 100 WET";
    if(type==FROST_DELAY)return p==0?"DELAY TIME IN MS":"HIGHER = MORE REPEATS";
    if((type==FROST_CHORUS || type==FROST_FLANGER) && p==0)return "MODULATION SPEED IN HZ";
    if(type==FROST_CHORUS && p==3)return "BASS: LOWS CLEAN, FX ON TOP";   /* INSTR, as the library models */
    if(type==FROST_FLANGER && p==2)return "SIGNED RESONANCE";
    if(type==FROST_REVERB)return p==3?"STD: LIGHTER DSP / HQ: FULL RATE":p==0?"HIGHER = LONGER TAIL":"HIGHER = BRIGHTER";
    return "HIGHER = DEEPER SWEEP";
}
#endif
