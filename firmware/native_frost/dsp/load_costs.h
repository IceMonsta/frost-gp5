/* DSP load of the experimental 48 kHz native NAM build, in cycles a block of 255,808. Included by engine/load_budget.h. */
#define FROST_LOAD_BASE_CYCLES 45400u
#define FROST_LOAD_BUDGET_DEFAULT 211000u   /* 48 kHz: 230,000 x 255,808 / 278,494 */
static const uint32_t frost_load_cost[FROST_EFFECTS] FROST_XDATA={
     /* 48 kHz native NAM build: 6,000,000 = not retuned for 48 kHz yet, refused. The others were measured on the pedal
      * in this build on 2026-12-23, each block alone and switched on, less the empty chain. Together they cost 5,000
      * to 9,000 more than the sum. */
     6000000, 7300, 5000, 9100, 6000000, 21000, 15700, 6000000,
     56200, 24400, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 43200, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 6000000, 6000000, 12100, 6000000, 6000000,
     6000000, 118600, 6000000, 6000000, 6000000, 6000000, 6000000, 16300,
     6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000, 6000000,
     6000000, 6000000, 6000000, 6000000, 6000000
};
typedef char FrostLoadCostTable[(sizeof frost_load_cost/sizeof frost_load_cost[0]==FROST_EFFECTS)?1:-1];
static const uint32_t frost_load_rv6_mode[4] FROST_XDATA={43200,42800,48300,57900};
static const uint32_t frost_load_fcm_quality[2] FROST_XDATA={118600,118600};
static const uint32_t frost_load_shimmer_quality[2] FROST_XDATA={6000000,6000000};
static const uint32_t frost_load_reverb_quality[2] FROST_XDATA={56200,116000};
static const uint32_t frost_load_reverse_quality[2] FROST_XDATA={6000000,6000000};
static const uint32_t frost_load_tape_quality[2] FROST_XDATA={6000000,6000000};
static const uint32_t frost_load_dualecho_quality[2] FROST_XDATA={6000000,6000000};
static const uint32_t frost_load_verbity2_quality[2] FROST_XDATA={6000000,6000000};
static const uint32_t frost_load_lofi_quality[2] FROST_XDATA={6000000,6000000};
static const uint32_t frost_load_clearcoat_quality[2] FROST_XDATA={6000000,6000000};
static const uint16_t frost_load_whammy_interval[7] FROST_GAP_DATA_OR(FROST_XDATA)={60000,60000,60000,60000,60000,60000,60000};
static const uint16_t frost_load_harmny_voice[6] FROST_GAP_DATA_OR(FROST_XDATA)={60000,60000,60000,60000,60000,60000};
