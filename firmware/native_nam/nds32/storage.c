#include "storage.h"
#include "hal/flash.h"
#include "kernel/a2r_blob.h"

#ifndef FROST_FLASH_AT
#define FROST_FLASH_AT(address) ((const volatile uint32_t *)(address))
#endif

_Static_assert(sizeof(frost_store_header_t) == FROST_STORE_HEADER, "Stored header size");
_Static_assert(FROST_STORE_BASE + FROST_CAPTURE_SLOTS * 2 * FROST_STORE_CAPTURE_BANK == FROST_STORE_CABS &&
               FROST_STORE_CABS + FROST_CAB_SLOTS * 2 * FROST_STORE_CAB_BANK == FROST_STORE_SETTINGS &&
               FROST_STORE_SETTINGS + 2 * FROST_STORE_SECTOR == FROST_STORE_END, "Storage map");
_Static_assert(FROST_STORE_HEADER + FROST_CAPTURE_BYTES <= FROST_STORE_CAPTURE_BANK &&
               FROST_STORE_HEADER + FROST_CAB_BYTES <= FROST_STORE_CAB_BANK, "Storage bank size");

typedef struct {
    uint32_t address, length, crc;
    char name[FROST_NAME + 1];
} entry_t;

static entry_t entries[FROST_CAPTURE_SLOTS + FROST_CAB_SLOTS];

static void copy_words(uint32_t *to, uint32_t address, unsigned bytes)
{
    const volatile uint32_t *from = FROST_FLASH_AT(address);
    for (unsigned i = 0; i < bytes / 4; ++i)
        to[i] = from[i];
}

static unsigned slots(unsigned kind)
{
    return kind == FROST_STORE_CAPTURE ? FROST_CAPTURE_SLOTS : FROST_CAB_SLOTS;
}

static entry_t *entry(unsigned kind, unsigned slot)
{
    if (kind >= FROST_STORE_KINDS || !slot || slot > slots(kind))
        return 0;
    return &entries[(kind == FROST_STORE_CAB ? FROST_CAPTURE_SLOTS : 0) + slot - 1];
}

static uint32_t bank_address(unsigned kind, unsigned slot, unsigned bank)
{
    unsigned index = 2 * (slot - 1) + bank;
    return kind == FROST_STORE_CAPTURE ? FROST_STORE_BASE + index * FROST_STORE_CAPTURE_BANK
                                       : FROST_STORE_CABS + index * FROST_STORE_CAB_BANK;
}

void frost_store_scan(void)
{
    for (unsigned kind = 0; kind < FROST_STORE_KINDS; ++kind) {
        unsigned most = kind == FROST_STORE_CAPTURE ? FROST_CAPTURE_BYTES : FROST_CAB_BYTES;
        for (unsigned slot = 1; slot <= slots(kind); ++slot) {
            entry_t *file = entry(kind, slot);
            uint32_t newest = 0;
            file->crc = 0;
            for (unsigned bank = 0; bank < 2; ++bank) {
                frost_store_header_t header;
                uint32_t address = bank_address(kind, slot, bank);
                if (*FROST_FLASH_AT(address) != FROST_STORE_MAGIC)
                    continue;
                copy_words((uint32_t *)&header, address, sizeof(header));
                if (a2r_crc32((const uint8_t *)&header, sizeof(header) - 4) != header.check || !header.crc ||
                    header.what != (kind | slot << 8 | (uint32_t)FROST_STORE_VERSION << 16) ||
                    !header.length || (header.length & 3u) || header.length > most ||
                    (file->crc && header.sequence <= newest))
                    continue;
                newest = header.sequence;
                file->address = address + FROST_STORE_HEADER;
                file->length = header.length;
                file->crc = header.crc;
                for (unsigned i = 0; i < FROST_NAME; ++i) {
                    unsigned char c = (unsigned char)header.name[i];
                    file->name[i] = (char)(c && (c < 32 || c > 126) ? '?' : c);
                }
                file->name[FROST_NAME] = 0;
            }
        }
    }
}

uint32_t frost_store_crc(unsigned kind, unsigned slot)
{
    const entry_t *file = entry(kind, slot);
    return file ? file->crc : 0;
}

const char *frost_store_name(unsigned kind, unsigned slot)
{
    const entry_t *file = entry(kind, slot);
    return file && file->crc ? file->name : "BUILT-IN";
}

/* The next occupied slot in either direction, past the built-in file at 0. Stays where it is at the end. */
unsigned frost_store_next(unsigned kind, unsigned slot, int direction)
{
    int at = (int)slot;
    for (;;) {
        at += direction < 0 ? -1 : 1;
        if (at < 0 || at > (int)slots(kind))
            return slot;
        if (!at || entry(kind, (unsigned)at)->crc)
            return (unsigned)at;
    }
}

unsigned frost_store_read(unsigned kind, unsigned slot, void *data)
{
    const entry_t *file = entry(kind, slot);
    if (!file || !file->crc)
        return 0;
    copy_words(data, file->address, file->length);
    return a2r_crc32(data, file->length) == file->crc ? file->length : 0;
}

/* Choices: a log over two sectors, in cells of 32 bytes. A record takes two cells; those of the first firmware with
 * storage took one and held no effect settings. A sector is erased only when the other one is full. */
enum { CELLS = FROST_STORE_SECTOR / 32, CELL_WORDS = 8, RECORD_WORDS = 16, VALUES_AT = 6,
       ORDER_AT = VALUES_AT + FROST_STORED_VALUES / 4, TIDY_CELLS = 16 };
#define OLD_RECORD_MAGIC 0x31534E46u         /* "FNS1" */
#define RECORD_MAGIC 0x32534E46u             /* "FNS2" */

_Static_assert(ORDER_AT < RECORD_WORDS - 1 && FROST_STORED_VALUES % 4 == 0, "Record size");

/* Sector addresses, 0 = none: to be cleared, being cleared, and cleared since the start. Only a sector cleared since the
 * start is used without another erase: after a power cut, a half-erased sector can look empty. */
static uint32_t due, clearing, cleared;
static uint32_t writing[RECORD_WORDS];                  /* the record being written */
static unsigned write_cell, written, part;               /* its place, the bytes done and those under way (0 = none) */

static uint32_t cell_address(unsigned cell)
{
    return FROST_STORE_SETTINGS + cell * 32;
}

/* Returns the record's cells, 0 when there is no good record. */
static unsigned read_record(unsigned cell, uint32_t *record)
{
    uint32_t magic = *FROST_FLASH_AT(cell_address(cell));
    unsigned cells = magic == RECORD_MAGIC ? 2 : magic == OLD_RECORD_MAGIC ? 1 : 0;
    if (!cells || cell % CELLS + cells > CELLS)
        return 0;
    copy_words(record, cell_address(cell), cells * 32);
    return a2r_crc32((const uint8_t *)record, cells * 32 - 4) == record[cells * CELL_WORDS - 1] ? cells : 0;
}

/* Returns the cells of the newest record and its place. */
static unsigned newest_record(uint32_t *record, unsigned *at)
{
    unsigned found = 0;
    uint32_t next[RECORD_WORDS];
    for (unsigned cell = 0; cell < 2 * CELLS; ++cell) {
        unsigned cells = read_record(cell, next);
        if (!cells || (found && (int32_t)(next[1] - record[1]) <= 0))
            continue;
        found = cells;
        *at = cell;
        for (unsigned word = 0; word < RECORD_WORDS; ++word)
            record[word] = word < cells * CELL_WORDS ? next[word] : 0;
    }
    return found;
}

int frost_settings_load(frost_settings_t *settings)
{
    uint32_t record[RECORD_WORDS] = {0};
    due = clearing = cleared = part = 0;
    unsigned at, cells = newest_record(record, &at);
    if (!cells)
        return 0;
    settings->mask = record[2];
    settings->capture = record[3] <= FROST_CAPTURE_SLOTS ? record[3] : 0;
    settings->cab = record[4] <= FROST_CAB_SLOTS ? record[4] : 0;
    settings->count = cells == 2 && record[5] <= FROST_STORED_VALUES ? record[5] : 0;
    settings->order = cells == 2 ? record[ORDER_AT] : 0;
    for (unsigned i = 0; i < FROST_STORED_VALUES; ++i)
        settings->value[i] = i < settings->count ? (uint8_t)(record[VALUES_AT + i / 4] >> 8 * (i % 4)) : 0;
    return 1;
}

static int blank(unsigned cell)
{
    const volatile uint32_t *word = FROST_FLASH_AT(cell_address(cell));
    for (unsigned i = 0; i < RECORD_WORDS; ++i)
        if (word[i] != 0xffffffffu)
            return 0;
    return 1;
}

/* Starts the next part, up to the end of a flash page. -1 = refused. */
static int write_part(void)
{
    uint32_t address = cell_address(write_cell) + written;
    part = sizeof(writing) - written;
    if (part > 256 - address % 256)
        part = 256 - address % 256;
    if (gp5_flash_program_begin(address, writing + written / 4, part, 100) >= 0)
        return 1;
    part = 0;
    return -1;
}

int frost_settings_tidy(void)
{
    if (part) {
        if (gp5_flash_service(100))
            return 1;
        written += part;
        part = 0;
        if (written < sizeof(writing))
            return write_part();
        uint32_t check[RECORD_WORDS];
        if (!read_record(write_cell, check) || check[1] != writing[1])
            return -1;
        unsigned sector = write_cell / CELLS;
        uint32_t other = cell_address((sector ^ 1u) * CELLS);
        if (write_cell + TIDY_CELLS >= (sector + 1) * CELLS && cleared != other)
            due = other;
        return 0;
    }
    if (due) {
        int left = gp5_flash_erase_begin(due, 100);
        if (left > 0)
            clearing = due;
        else if (!left)
            cleared = due;
        due = 0;
    } else if (clearing && !gp5_flash_service(100)) {
        cleared = clearing;
        clearing = 0;
    }
    return clearing != 0;
}

int frost_settings_save(const frost_settings_t *settings)
{
    while (part || clearing)
        frost_settings_tidy();
    uint32_t last[RECORD_WORDS] = {0}, *record = writing;
    unsigned at = 0, cells = newest_record(last, &at), sector = at / CELLS, next = at + cells;
    for (unsigned word = 0; word < RECORD_WORDS; ++word)
        record[word] = 0;
    record[0] = RECORD_MAGIC;
    record[1] = last[1] + 1;
    record[2] = settings->mask;
    record[3] = settings->capture;
    record[4] = settings->cab;
    record[5] = settings->count;
    record[ORDER_AT] = settings->order;
    for (unsigned i = 0; i < FROST_STORED_VALUES; ++i)
        record[VALUES_AT + i / 4] |= (uint32_t)settings->value[i] << 8 * (i % 4);
    record[RECORD_WORDS - 1] = a2r_crc32((const uint8_t *)record, sizeof(writing) - 4);
    /* Skip records a power cut left half written. */
    while (next + 2 <= (sector + 1) * CELLS && !blank(next))
        ++next;
    if (next + 2 > (sector + 1) * CELLS) {
        sector ^= cells != 0;
        next = sector * CELLS;
        due = 0;
        if (cleared != cell_address(next) && gp5_flash_erase(cell_address(next)))
            return 0;
        cleared = 0;
    }
    write_cell = next;
    written = 0;
    return write_part() > 0;
}
