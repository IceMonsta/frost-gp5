#ifndef FROST_NATIVE_STORAGE_H
#define FROST_NATIVE_STORAGE_H
#include <stdint.h>

/* Controller flash between this image and Frost's own files, unused by regular Frost. The build limits the flash
 * driver to this range, so Frost and Valeton presets (from 0x13F000) are out of reach.
 * Frost itself (FROST_CAPTURES_ONLY) keeps captures here and nothing else: its cabs are the IR files (preset_store.h).
 *
 * Every slot has two banks. The computer writes the older bank, its header last, so an interrupted write leaves the
 * previous file in place. The bank with the higher sequence counts. tools/native_nam_files.py is the writer. */
#define FROST_STORE_BASE 0x060000u
#ifdef FROST_CAPTURES_ONLY
#define FROST_STORE_CABS 0x13C000u            /* the captures' end */
#define FROST_CAPTURE_PLACES 55
#define FROST_CAB_PLACES 0
#else
#define FROST_STORE_CABS 0x0D8000u
#define FROST_CAPTURE_PLACES 30
#define FROST_CAB_PLACES 20
#endif
#define FROST_STORE_SETTINGS (FROST_STORE_CABS + FROST_CAB_PLACES * 0x2000u)
#define FROST_STORE_END (FROST_STORE_SETTINGS + 0x2000u)

enum {
    FROST_STORE_VERSION = 1,
    FROST_STORE_SECTOR = 0x1000,
    FROST_STORE_CAPTURE_BANK = 0x2000,
    FROST_STORE_CAB_BANK = 0x1000,
    FROST_STORE_HEADER = 64,
    FROST_CAPTURE_SLOTS = FROST_CAPTURE_PLACES,
    FROST_CAB_SLOTS = FROST_CAB_PLACES,
    FROST_CAPTURE_BYTES = 4608,
    FROST_CAB_BYTES = 16 + 4 * 512,
    FROST_NAME = 24,
    FROST_STORED_VALUES = 32                 /* room for effect settings */
};
enum { FROST_STORE_CAPTURE, FROST_STORE_CAB, FROST_STORE_KINDS };
#define FROST_STORE_MAGIC 0x31464E46u        /* "FNF1" */

typedef struct {
    uint32_t magic, sequence, what;          /* what: kind | slot (from 1) << 8 | version << 16 */
    uint32_t length, crc;                    /* the data after the header */
    char name[32];
    uint32_t zero[2], check;                 /* CRC-32 of the 60 bytes before it */
} frost_store_header_t;

typedef struct {
    uint32_t mask, capture, cab;             /* stages on; file slots, 0 = built in */
    uint32_t count;                          /* effect settings known to the firmware that saved this */
    uint8_t value[FROST_STORED_VALUES];
    uint32_t order;                          /* of the effects (order.h), 0 = saved before they could move */
} frost_settings_t;

/* Main loop only. Slots count from 1; slot 0 is the built-in file and has no storage. */
void frost_store_scan(void);
uint32_t frost_store_crc(unsigned kind, unsigned slot);          /* 0 = empty */
const char *frost_store_name(unsigned kind, unsigned slot);
unsigned frost_store_next(unsigned kind, unsigned slot, int direction);
unsigned frost_store_read(unsigned kind, unsigned slot, void *data);   /* bytes, or 0 when damaged */
int frost_settings_load(frost_settings_t *settings);
/* Starts a save (0 = refused); frost_settings_tidy, called every main-loop pass, writes it in short pieces, as a write or
 * an erase only gets the time between audio blocks. It also clears the log's other sector before it is needed.
 * Returns 1 while busy, -1 once when a save did not read back. */
int frost_settings_save(const frost_settings_t *settings);
int frost_settings_tidy(void);
#endif
