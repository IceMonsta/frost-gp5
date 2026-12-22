/* The native profile's file slots, saved choices and the address limits of its flash driver. */
#include <assert.h>
#include <stdio.h>
#include "hal/flash.h"
#include "nds32/storage.h"
#include "kernel/a2r_blob.h"
#include "flash_range.h"

static uint32_t payload[FROST_CAPTURE_BYTES / 4], copy[FROST_CAPTURE_BYTES / 4];

static uint32_t bank(unsigned kind, unsigned slot, unsigned second)
{
    return kind == FROST_STORE_CAPTURE ? FROST_STORE_BASE + (2 * (slot - 1) + second) * FROST_STORE_CAPTURE_BANK
                                       : FROST_STORE_CABS + (2 * (slot - 1) + second) * FROST_STORE_CAB_BANK;
}

static void put(unsigned kind, unsigned slot, unsigned second, uint32_t sequence, unsigned bytes, uint32_t fill)
{
    uint32_t address = bank(kind, slot, second);
    frost_store_header_t header = {FROST_STORE_MAGIC, sequence, kind | slot << 8 | FROST_STORE_VERSION << 16, bytes, 0,
                                   {0}, {0}, 0};
    for (unsigned i = 0; i < bytes / 4; ++i)
        payload[i] = fill * (i + 1);
    snprintf(header.name, sizeof(header.name), "File %u", (unsigned)fill);
    header.crc = a2r_crc32((const uint8_t *)payload, bytes);
    header.check = a2r_crc32((const uint8_t *)&header, sizeof(header) - 4);
    memset(test_flash + address, 0xff, kind == FROST_STORE_CAPTURE ? 0x2000 : 0x1000);
    memcpy(test_flash + address, &header, sizeof(header));
    memcpy(test_flash + address + sizeof(header), payload, bytes);
}

static void check_files(void)
{
    /* Leftover data of another firmware is not a file. */
    for (uint32_t i = 0; i < TEST_FLASH_BYTES; ++i)
        test_flash[i] = (uint8_t)(i * 37 + (i >> 9));
    frost_store_scan();
    for (unsigned slot = 1; slot <= FROST_CAPTURE_SLOTS; ++slot)
        assert(!frost_store_crc(FROST_STORE_CAPTURE, slot));
    assert(!frost_store_next(FROST_STORE_CAPTURE, 0, 1) && !strcmp(frost_store_name(FROST_STORE_CAB, 3), "BUILT-IN"));

    for (unsigned slot = 1; slot <= FROST_CAPTURE_SLOTS; ++slot)
        put(FROST_STORE_CAPTURE, slot, slot & 1u, slot, FROST_CAPTURE_BYTES, slot);
    for (unsigned slot = 1; slot <= FROST_CAB_SLOTS; ++slot)
        put(FROST_STORE_CAB, slot, slot & 1u, slot, FROST_CAB_BYTES, 100 + slot);
    frost_store_scan();
    unsigned at = 0, count = 0;
    for (unsigned next; (next = frost_store_next(FROST_STORE_CAPTURE, at, 1)) != at; at = next)
        ++count;
    assert(count == FROST_CAPTURE_SLOTS && at == FROST_CAPTURE_SLOTS);
    for (unsigned slot = 1; slot <= FROST_CAPTURE_SLOTS; ++slot) {
        char name[16];
        snprintf(name, sizeof(name), "File %u", slot);
        assert(!strcmp(frost_store_name(FROST_STORE_CAPTURE, slot), name));
        assert(frost_store_read(FROST_STORE_CAPTURE, slot, copy) == FROST_CAPTURE_BYTES && copy[7] == 8 * slot);
    }
    assert(frost_store_read(FROST_STORE_CAB, FROST_CAB_SLOTS, copy) == FROST_CAB_BYTES && copy[0] == 120);

    /* The newer bank wins; a damaged header falls back to the older one; damaged data is refused. */
    put(FROST_STORE_CAPTURE, 5, 0, 9, FROST_CAPTURE_BYTES, 55);
    frost_store_scan();
    assert(frost_store_read(FROST_STORE_CAPTURE, 5, copy) && copy[0] == 55);
    test_flash[bank(FROST_STORE_CAPTURE, 5, 0) + 30] ^= 1;
    frost_store_scan();
    assert(frost_store_read(FROST_STORE_CAPTURE, 5, copy) && copy[0] == 5);
    test_flash[bank(FROST_STORE_CAPTURE, 5, 1) + 4000] ^= 1;
    frost_store_scan();
    assert(frost_store_crc(FROST_STORE_CAPTURE, 5) && !frost_store_read(FROST_STORE_CAPTURE, 5, copy));
    /* A file copied to another slot, and slots that do not exist. */
    memcpy(test_flash + bank(FROST_STORE_CAPTURE, 5, 0), test_flash + bank(FROST_STORE_CAPTURE, 6, 0), 0x2000);
    memset(test_flash + bank(FROST_STORE_CAPTURE, 5, 1), 0xff, 0x2000);
    frost_store_scan();
    assert(!frost_store_crc(FROST_STORE_CAPTURE, 5) && frost_store_next(FROST_STORE_CAPTURE, 4, 1) == 6 &&
           frost_store_next(FROST_STORE_CAPTURE, 6, -1) == 4 && frost_store_next(FROST_STORE_CAPTURE, 1, -1) == 0);
    assert(!frost_store_crc(FROST_STORE_CAPTURE, 31) && !frost_store_crc(FROST_STORE_CAB, 21) &&
           !frost_store_crc(FROST_STORE_KINDS, 1) && !frost_store_read(FROST_STORE_CAPTURE, 0, copy));
    puts("files                  30 captures and 20 cabs found by slot; damaged and misplaced files refused");
}

static int same(const frost_settings_t *a, const frost_settings_t *b)
{
    return a->mask == b->mask && a->capture == b->capture && a->cab == b->cab && a->count == b->count && a->order == b->order &&
           !memcmp(a->value, b->value, sizeof(a->value));
}

static frost_settings_t choices(unsigned i)
{
    frost_settings_t s = {i & 255u, i % 31, i % 21, 16, {0}, i * 0x9E3779B9u};
    for (unsigned j = 0; j < s.count; ++j)
        s.value[j] = (uint8_t)(i * 7 + j * 29);
    return s;
}

/* A record of the first firmware with storage: 32 bytes, no effect settings. */
static void old_record(unsigned cell, uint32_t sequence, uint32_t mask, uint32_t capture)
{
    uint32_t record[8] = {0x31534E46u, sequence, mask, capture, 2};
    record[7] = a2r_crc32((const uint8_t *)record, 28);
    memcpy(test_flash + FROST_STORE_SETTINGS + 32 * cell, record, 32);
}

/* A save with the main loop running until it is written. */
static int save(const frost_settings_t *settings)
{
    int state;
    if (!frost_settings_save(settings))
        return 0;
    while ((state = frost_settings_tidy()) > 0) {
    }
    return !state;
}

static void check_settings(void)
{
    frost_settings_t now = {0}, last = {3, 0, 0, 0, {0}, 0};
    assert(!frost_settings_load(&now));                  /* leftover data is not a saved choice */
    test_flash_erases = 0;
    for (unsigned i = 0; i < 1000; ++i) {
        last = choices(i);
        assert(save(&last) && frost_settings_load(&now) && same(&now, &last));
    }
    printf("saved choices          1000 saves, %u sector erases\n", test_flash_erases);
    assert(test_flash_erases <= 17);
    /* With the main loop running, no save erases: the other sector is cleared before. Power fails now and then, and
     * a save can come in the middle of clearing. */
    unsigned waited = 0, restarts = 0;
    test_flash_erases = 0;
    for (unsigned i = 0; i < 5000; ++i) {
        last = choices(i + 3);
        unsigned before = test_flash_erases, passes = i % 5000 < 2500 ? 12 : i * 7 % 9;
        assert(frost_settings_save(&last));
        if (i % 13 == 0)                                 /* another change while this one is being written */
            assert(frost_settings_save(&last));
        waited += i < 2500 && test_flash_erases != before;
        for (unsigned pass = 0; pass < passes; ++pass)
            frost_settings_tidy();
        if (i >= 2500 && i % 11 == 0) {                  /* the pedal starts again, perhaps with a half-erased sector */
            frost_settings_t older = choices(i + 2);
            test_flash_erasing = test_flash_writing = 0;
            ++restarts;
            assert(frost_settings_load(&now) && (same(&now, &last) || (passes < 7 && same(&now, &older))));
        }
    }
    while (frost_settings_tidy() > 0) {
    }
    assert(!waited && frost_settings_load(&now) && same(&now, &last));
    printf("clearing ahead         5000 saves, %u erases, no save waited, %u restarts\n", test_flash_erases, restarts);
    /* Power fails after every possible step of a save, through two full sectors. */
    unsigned cuts = 0;
    for (unsigned i = 0; i < 300; ++i) {
        frost_settings_t next = choices(i + 5), found;
        for (test_flash_power = 0;; ) {
            long step = test_flash_power;
            int done = save(&next);
            test_flash_power = -1;
            test_flash_erasing = test_flash_writing = 0;
            assert(frost_settings_load(&found) && (same(&found, &last) || same(&found, &next)));
            if (done) {
                assert(same(&found, &next));
                break;
            }
            ++cuts;
            test_flash_power = step + 1;
        }
        last = next;
    }
    printf("power cuts             %u interrupted saves, always the old or the new choice\n", cuts);
    /* Choices of the first firmware with storage, also with its log about to turn over. */
    for (unsigned filled = 1; filled <= 128; ++filled) {
        memset(test_flash + FROST_STORE_SETTINGS, 0xff, 2 * FROST_STORE_SECTOR);
        for (unsigned cell = 0; cell < filled; ++cell)
            old_record(cell, 40 + cell, 3 + cell, 1 + cell % 30);
        assert(frost_settings_load(&now) && now.mask == 2 + filled && now.capture == 1 + (filled - 1) % 30 && now.cab == 2 &&
               !now.count && !now.order);
        for (unsigned i = 0; i < 3; ++i) {
            last = choices(filled + i);
            assert(save(&last) && frost_settings_load(&now) && same(&now, &last));
        }
    }
    puts("older choices          read and continued from every place in their log");
}

static void check_range(void)
{
    for (uint32_t address = 0; address < 0x200000; address += 0x100)
        assert(in_store(address, 0x100) == (address >= FROST_STORE_BASE && address < FROST_STORE_END));
    assert(!in_store(FROST_STORE_BASE - 4, 8) && !in_store(FROST_STORE_END - 4, 8) && in_store(FROST_STORE_END - 4, 4));
    assert(!in_store(0xfffffffcu, 8) && !in_store(FROST_STORE_BASE, 0xffffffffu) && !in_store(0x13f000, 4));
    puts("flash driver           writes only 0x060000-0x101FFF; Frost and Valeton presets refused");
}

/* What tools/native_nam_files.py wrote, read by the firmware's code. */
static void check_dump(const char *path)
{
    FILE *file = fopen(path, "rb");
    assert(file && fread(test_flash, 1, TEST_FLASH_BYTES, file) == TEST_FLASH_BYTES);
    fclose(file);
    frost_store_scan();
    assert(frost_store_read(FROST_STORE_CAPTURE, 30, copy) == 4448 && copy[0] == 0x31523241u);
    assert(!strcmp(frost_store_name(FROST_STORE_CAPTURE, 30), "Last capture"));
    assert(frost_store_read(FROST_STORE_CAB, 20, copy) == FROST_CAB_BYTES && copy[0] == 0x31424143u);
    assert(!frost_store_crc(FROST_STORE_CAPTURE, 1));
    puts("file loader            its files are read back by the firmware's code");
}

int main(int argc, char **argv)
{
    check_range();
    check_files();
    check_settings();
    if (argc > 1)
        check_dump(argv[1]);
    return 0;
}
