"""tools/slot_layout.py: wire, preset and storage layouts for the firmware's slot count (9-slot work).

Mirrors the C formulas (firmware/protocol/*_wire.h, firmware/controller/preset_store.h) so
tests build and check frames for whatever FROST_SLOT_COUNT engine/metadata.h sets. For six
slots every value is the original layout (route 32/44 bytes, 1071 preset words, ...)."""
import re
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
N = int(re.search(r'#define FROST_SLOT_COUNT (\d+)u', (ROOT / 'engine/metadata.h').read_text()).group(1))
EMPTY = 255


def slots(*values, fill=EMPTY):
    """A per-slot tuple: the given values, then `fill` up to N slots."""
    return tuple(values) + (fill,) * (N - len(values))


def order(*values):
    """A permutation of 0..N-1: the given positions first, then the remaining slots in order."""
    return tuple(values) + tuple(s for s in range(N) if s not in values)


def ext_order(t):
    """A six-entry order tuple extended with the extra slots in place (6, 7, 8 for nine)."""
    return tuple(t) + tuple(range(len(t), N))


def pad4(n):
    return (n + 3) & ~3


# route status/write 0x7f41/0x7f42 (sync_wire.h)
ROUTE_SLOT_BYTES = pad4(2 * N)
ROUTE_REPLY = 32 + ROUTE_SLOT_BYTES
ROUTE_WRITE = 20 + ROUTE_SLOT_BYTES
ROUTE_PAD = ROUTE_SLOT_BYTES - 2 * N
# preset words (preset_wire.h)
PW_TYPES, PW_ORDER, PW_ENABLED, PW_BYPASS = 3, 3 + N, 3 + 2 * N, 3 + 3 * N
PW_PARAMS, PW_TAPS, PW_IR = 3 + 4 * N, 3 + 7 * N, 5 + 7 * N
IR_SAMPLES = 8                  # per cabinet on the DSP; the controller plays the whole of it (effects/cabinet_ir/ir.h)
PRESET_WORDS = PW_IR + 2 * IR_SAMPLES
PARAMETERS = 10
EXTENSION_WORDS = (PARAMETERS - 3) * N
PRESET_MAX_WORDS = PRESET_WORDS + EXTENSION_WORDS
COMPACT_WORDS = PW_IR + EXTENSION_WORDS
# quick preset (quick_preset_wire.h)
QUICK_ORDER_AT = 17
QUICK_ORDER_BITS = 3 if N <= 8 else 4
QUICK_ORDER_BYTES = (QUICK_ORDER_BITS * N + 7) // 8
QUICK_MASK_AT = QUICK_ORDER_AT + QUICK_ORDER_BYTES
QUICK_MASK_BYTES = (N + 7) // 8
QUICK_RESERVED_AT = QUICK_MASK_AT + QUICK_MASK_BYTES
QUICK_SLOTS_AT = QUICK_RESERVED_AT + 1
QUICK_HEADER = QUICK_SLOTS_AT + 2 * N
QUICK_MAX = min(QUICK_HEADER + 5 * PARAMETERS * N, 400)


def quick_order(positions):
    """Order bytes for the quick header (order[position] = slot)."""
    v = 0
    for i, s in enumerate(positions):
        v |= s << (QUICK_ORDER_BITS * i)
    return v.to_bytes(QUICK_ORDER_BYTES, 'little')


def quick_mask(mask):
    return mask.to_bytes(QUICK_MASK_BYTES, 'little')


# slot-load meter 0x7f3e, website chain reply 7E 18
SLOT_LOAD_WORDS = 8 + 2 * N
SLOT_LOAD_BYTES = 4 + 4 * SLOT_LOAD_WORDS
CHAIN_REPLY = 3 * N + 10
# stored preset records and files (preset_store.h)
RECORD_BYTES = 264 if N == 6 else 40 + 44 * N
RECORD_REFS = 248 if N == 6 else 32 + 44 * N
RECORDS_PER_FILE = 15 if N == 6 else 4032 // RECORD_BYTES
PRESET_PREFIX = 'pst-' if N == 6 else 'psx-'
IR_SLOTS = 63 if N == 6 else 42
STORAGE = 2 if N == 6 else 6


def ctl_of(rec):
    return rec[27] if N == 6 else rec[30] | rec[31] << 8


def from_six(w):
    """A six-slot preset word list (1071 or 1101 words) in this slot count's layout: slots 7..N
    EMPTY and in place, their words zero (what the firmware does to a six-slot preset). Of the two
    512-tap cabinets the DSP keeps the first IR_SAMPLES taps."""
    w = list(w)
    if N == 6:
        return w
    extra = N - 6
    out = w[:3] + w[3:9] + [EMPTY] * extra + w[9:15] + list(range(6, N)) + w[15:21] + [0] * extra
    out += w[21:27] + [0] * extra + w[27:45] + [0] * (3 * extra)
    out += [min(taps, IR_SAMPLES) for taps in w[45:47]] + w[47:47+IR_SAMPLES] + w[559:559+IR_SAMPLES]
    if len(w) > 1071:
        out[0] = 6
        for slot in range(6):
            out += w[1071+5*slot:1076+5*slot] + [0]*2
        out += [0] * (7 * extra)
    return out


def reads(words):
    """Download exchanges for a body: one per five words plus the two descriptors."""
    return (words + 4) // 5 + 2


def at(i):
    """The word index in this layout of six-slot preset word index i (3..8 types, 9..14 order,
    15..20 enabled, 21..26 bypass, 27..44 parameters, 45..46 taps, 47..1070 IR, 1071.. extension)."""
    for start, end, base in ((3, 9, PW_TYPES), (9, 15, PW_ORDER), (15, 21, PW_ENABLED), (21, 27, PW_BYPASS),
                             (27, 45, PW_PARAMS), (45, 47, PW_TAPS), (47, 559, PW_IR), (559, 1071, PW_IR + IR_SAMPLES), (1071, 1101, PRESET_WORDS)):
        if start <= i < end:
            return base + ((i-start)//5)*7 + (i-start)%5 if start == 1071 else base + i - start
    return i
