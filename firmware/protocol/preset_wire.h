#ifndef FROST_PRESET_WIRE_H
#define FROST_PRESET_WIRE_H
#include "slot_wire.h"
#include "engine/metadata.h"
#define FROST_PRESET_COMMAND 0x7f43u
#define FROST_PRESET_REQUEST_BYTES 48u
#define FROST_PRESET_REPLY_BYTES 48u
/* Word layout for N = FROST_SLOT_COUNT slots (9-slot work: offsets in N; at N = 6 they are the
 * original 3/9/15/21/27/45/47 and 1071 words). 0 version, 1 sample rate, 2 pre_count, then
 * types[N], order[N], enabled[N], bypass[N], parameters 0..2 [N][3], IR taps[2], IR samples
 * [2][512]. */
#define FROST_PW_TYPES 3u
#define FROST_PW_ORDER (3u+FROST_SLOT_COUNT)
#define FROST_PW_ENABLED (3u+2u*FROST_SLOT_COUNT)
#define FROST_PW_BYPASS (3u+3u*FROST_SLOT_COUNT)
#define FROST_PW_PARAMS (3u+4u*FROST_SLOT_COUNT)
#define FROST_PW_TAPS (3u+7u*FROST_SLOT_COUNT)
#define FROST_PW_IR (5u+7u*FROST_SLOT_COUNT)
#ifndef FROST_NATIVE_48K
#define FROST_PW_IR_SAMPLES 512u
#else
#define FROST_PW_IR_SAMPLES 8u
#endif
#define FROST_PRESET_WORDS (FROST_PW_IR+2u*FROST_PW_IR_SAMPLES)
/* Versions 2/4 append parameters 3..7/3..9 in slot-major order after
 * the unchanged version-1 body. Versions 3/5 are their compact equivalents,
 * omitting IR samples and keeping the DSP's held IRs on commit. Versions 6/7
 * keep the 4/5 lengths and use the new nine-band EQ layout. */
#define FROST_PRESET_EXTENSION_WORDS (FROST_SLOT_COUNT*(FROST_PARAMETERS-3u))
#define FROST_PRESET_MAX_WORDS (FROST_PRESET_WORDS+FROST_PRESET_EXTENSION_WORDS)
#define FROST_PRESET_VERSION_COMPACT 7u
#define FROST_PRESET_COMPACT_WORDS (FROST_PW_IR+FROST_PRESET_EXTENSION_WORDS)
static inline unsigned frost_preset_words(uint32_t version)
{return (version==5u || version==7u)?FROST_PRESET_COMPACT_WORDS:(version==4u || version==6u)?FROST_PRESET_MAX_WORDS:
    version==3u?FROST_PW_IR+5u*FROST_SLOT_COUNT:version==2u?FROST_PRESET_WORDS+5u*FROST_SLOT_COUNT:FROST_PRESET_WORDS;}
static inline unsigned frost_preset_stride(uint32_t version)
{return version==2u || version==3u?5u:FROST_PARAMETERS-3u;}
static inline unsigned frost_preset_compact(uint32_t version)
{return version==3u || version==5u || version==FROST_PRESET_VERSION_COMPACT;}
#define FROST_PRESET_CHUNK_WORDS 5u
/* Explicit little-endian words, not native struct memory.
 * Request: version/token/op/session/base_revision/index/data[5].
 * Reply: version/token/status/revision/session/state/next/token_floor/phase/
 * committed_revision/prefix_crc32. */
enum { FROST_PRESET_STATUS, FROST_PRESET_BEGIN, FROST_PRESET_WRITE,
       FROST_PRESET_COMMIT, FROST_PRESET_ABORT };
enum { FROST_TRANSFER_EMPTY, FROST_TRANSFER_RECEIVING, FROST_TRANSFER_ACCEPTED,
       FROST_TRANSFER_COMPLETE, FROST_TRANSFER_INVALID, FROST_TRANSFER_ABORTED };
#endif
