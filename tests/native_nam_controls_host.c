/* PARA, footswitch, saved choices and the file name on the screen, in the native profile's real controller code. */
#include <assert.h>
#include <stdio.h>
#include "gp5_firmware.h"
#include "bt/ble.h"
#include "nds32/native_audio.h"
#include "nds32/settings.h"
#include "nds32/storage.h"
#include "kernel/a2r_blob.h"
#include "audio.h"

struct ble_state ble;
uint32_t frost_ble_empty, frost_ble_worst_us = 41, frost_ble_request_us;
volatile uint32_t gp5_flash_hold_worst = 640, gp5_flash_windows;
static int advertising;
void gp5_bt_set_enabled(int on) { advertising = on; }

static uint32_t now, blocks;
static unsigned heard_mask, heard_capture, heard_cab, busy, fault;
static uint16_t panel[GP5_SCREEN_W * GP5_SCREEN_H];

uint32_t gp5_ms(void) { return now; }
void gp5_blit(unsigned x, unsigned y, unsigned w, unsigned h, const uint16_t *pixels)
{
    for (unsigned row = 0; row < h; ++row)
        memcpy(panel + (y + row) * GP5_SCREEN_W + x, pixels + row * w, (size_t)w * 2);
}
int frost_native_start(unsigned capture, unsigned cab) { heard_capture = capture; heard_cab = cab; return 1; }
void frost_native_enable(unsigned mask) { heard_mask = mask; }
void frost_native_select(unsigned capture, unsigned cab) { heard_capture = capture; heard_cab = cab; }
void frost_native_poll(void) {}
unsigned frost_native_busy(void) { return busy; }
unsigned frost_native_fault(void) { return fault; }
static frost_tuning_t heard;
void frost_native_tune(const frost_tuning_t *tuning) { heard = *tuning; }
uint32_t frost_native_blocks(void) { return blocks; }

static void wait(unsigned ms)
{
    for (unsigned i = 0; i < ms; i += 10) {
        now += 10;
        ++blocks;
        fw_tick();
        while (fw_draw(0) && now > 2000)
            ;
    }
}

static void midi(unsigned status, unsigned number, unsigned amount)
{
    uint8_t message[3] = {(uint8_t)status, (uint8_t)number, (uint8_t)amount};
    fw_midi(message, 3);
}

static void shot(const char *directory, const char *name)
{
    char path[512];
    wait(20);
    if (!directory)
        return;
    snprintf(path, sizeof(path), "%s/%s.ppm", directory, name);
    FILE *file = fopen(path, "wb");
    assert(file);
    fprintf(file, "P6 %d %d 255\n", GP5_SCREEN_W, GP5_SCREEN_H);
    for (unsigned i = 0; i < GP5_SCREEN_W * GP5_SCREEN_H; ++i) {
        uint16_t p = panel[i];
        fputc((p >> 11) * 255 / 31, file);
        fputc((p >> 5 & 63) * 255 / 63, file);
        fputc((p & 31) * 255 / 31, file);
    }
    fclose(file);
}

static void put(unsigned kind, unsigned slot, const char *name)
{
    uint32_t data[4] = {slot, 1, 2, 3}, address = kind == FROST_STORE_CAPTURE
        ? FROST_STORE_BASE + 2 * (slot - 1) * FROST_STORE_CAPTURE_BANK : FROST_STORE_CABS + 2 * (slot - 1) * FROST_STORE_CAB_BANK;
    frost_store_header_t header = {FROST_STORE_MAGIC, 1, kind | slot << 8 | FROST_STORE_VERSION << 16, sizeof(data),
                                   a2r_crc32((const uint8_t *)data, sizeof(data)), {0}, {0}, 0};
    strncpy(header.name, name, FROST_NAME);
    header.check = a2r_crc32((const uint8_t *)&header, sizeof(header) - 4);
    memcpy(test_flash + address, &header, sizeof(header));
    memcpy(test_flash + address + sizeof(header), data, sizeof(data));
}

static uint32_t value(uint32_t id);
/* The blocks as the computer sees them, against a text such as "0123456789". */
static int order_is(const char *blocks)
{
    for (unsigned place = 0; place < 10; ++place)
        if (value(5 + place) != (unsigned)(blocks[place] - '0'))
            return 0;
    return 1;
}

static uint32_t value(uint32_t id)
{
    uint32_t v = 0;
    assert(fw_param_get(id, &v));
    return v;
}

int main(int argc, char **argv)
{
    const char *directory = argc > 1 ? argv[1] : 0;
    frost_settings_t saved = {0};
    memset(test_flash, 0xff, TEST_FLASH_BYTES);
    put(FROST_STORE_CAPTURE, 3, "Plexi bright");
    put(FROST_STORE_CAPTURE, 12, "WWWWWWWWWWWWWWWWWWWWWWWW");
    put(FROST_STORE_CAB, 1, "V30 close");
    fw_init();
    assert(heard_mask == FROST_NATIVE_START && !heard_capture && !heard_cab && advertising);
    while (now < 3000)
        wait(10);
    shot(directory, "start");

    /* Turning without a press only selects a block. */
    fw_para_turn(1);
    fw_para_turn(-1);
    wait(3000);
    assert(heard_mask == FROST_NATIVE_START && !heard_capture && !frost_settings_load(&saved));

    /* NAM: press, then BUILT-IN, 3, 12, and back down to OFF. */
    fw_para_click();
    fw_para_turn(1);
    assert(value(0) == 3 && !heard_capture);     /* shown at once, loaded when the knob rests */
    fw_para_turn(1);
    fw_para_turn(5);
    wait(200);
    assert(value(0) == 12 && !heard_capture && (value(3) & 1));
    wait(100);
    assert(heard_capture == 12);
    shot(directory, "long-name");
    fw_para_turn(-1);
    wait(300);
    assert(heard_capture == 3);
    shot(directory, "editing");
    wait(2000);
    assert(frost_settings_load(&saved) && saved.capture == 3 && saved.mask == FROST_NATIVE_START);
    fw_para_turn(-2);
    assert(value(0) == 0 && !(heard_mask & FROST_NATIVE_MODEL));
    wait(300);
    shot(directory, "off");
    fw_para_turn(1);
    assert(value(0) == 0 && (heard_mask & FROST_NATIVE_MODEL));
    fw_para_turn(1);
    fw_para_click();

    /* The footswitch bypasses the selected block only and keeps its file. */
    fw_foot_down();
    assert(heard_mask == FROST_NATIVE_CAB && value(0) == 3);
    fw_foot_down();
    assert(heard_mask == FROST_NATIVE_BOTH && value(0) == 3);
    fw_para_turn(4);
    fw_foot_down();
    assert(heard_mask == (FROST_NATIVE_BOTH | FROST_NATIVE_ECHO));
    shot(directory, "delay");
    /* Every other effect: its own bit by footswitch, its settings behind a press. */
    static const unsigned chain[10] = {FROST_NATIVE_GATE, FROST_NATIVE_WAH, FROST_NATIVE_COMP, FROST_NATIVE_DRIVE, FROST_NATIVE_MODEL, FROST_NATIVE_CAB,
                                      FROST_NATIVE_EQ, FROST_NATIVE_CHORUS, FROST_NATIVE_ECHO, FROST_NATIVE_REVERB};
    fw_para_turn(-20);
    for (unsigned slot = 0; slot < 10; ++slot, fw_para_turn(1)) {
        unsigned before = heard_mask;
        fw_foot_down();
        assert(heard_mask == (before ^ chain[slot]));
        fw_foot_down();
        assert(heard_mask == before);
        if (slot == 4 || slot == 5)
            continue;
        static const uint8_t first[10] = {16, 32, 35, 17, 0, 0, 20, 23, 26, 29}, lines[10] = {1, 3, 2, 3, 0, 0, 3, 3, 3, 3};
        unsigned id = first[slot], count = lines[slot];
        fw_para_click();
        fw_para_turn(-3);                    /* stays on the first setting */
        for (unsigned line = 0; line < count; ++line, fw_para_turn(1)) {
            uint32_t was = value(id + line);
            frost_tuning_t old = heard;
            assert(was == frost_setting[id + line - 16].initial);
            fw_para_click();
            wait(100);
            fw_para_turn(1);
            assert(value(id + line) == was + 1 && memcmp(&old, &heard, sizeof(heard)));
            if (!line)
                shot(directory, slot == 3 ? "drive-editing" : slot == 1 ? "wah-editing" : slot == 2 ? "comp-editing" : slot == 6 ? "eq-editing" : slot == 8 ? "delay-editing" : "page");
            wait(100);
            fw_para_turn(-1);
            assert(value(id + line) == was && !memcmp(&old, &heard, sizeof(heard)));
            fw_para_click();
        }
        fw_foot_down();                      /* on the page too */
        assert(heard_mask == (before ^ chain[slot]));
        fw_foot_down();
        fw_para_turn(9);                     /* BACK is the last line */
        if (slot == 3)
            shot(directory, "drive-back");
        fw_para_click();
        assert(heard_mask == before);
    }
    fw_foot_down();
    fw_foot_down();
    assert(heard_mask == (FROST_NATIVE_BOTH | FROST_NATIVE_ECHO));
    fw_para_turn(-4);
    fw_para_click();
    fw_para_turn(1);
    fw_para_click();
    wait(2500);
    assert(heard_cab == 1);
    shot(directory, "cab");

    /* Limits, a fast turn, and holding PARA to leave from the middle of an edit. */
    fw_para_turn(-9);
    fw_para_turn(3);
    fw_para_click();
    fw_para_click();
    wait(100);
    for (unsigned i = 0; i < 60; ++i)
        fw_para_turn(1);
    assert(value(17) == 100);
    wait(100);
    fw_para_turn(-1);
    fw_para_turn(-1);
    assert(value(17) == 94);
    fw_para_hold();
    fw_para_turn(2);
    fw_foot_down();
    assert(value(17) == 94 && !(heard_mask & FROST_NATIVE_CAB));
    fw_foot_down();
    wait(2500);
    assert(frost_settings_load(&saved) && saved.count == FROST_SETTINGS && saved.value[FROST_SET_DRIVE] == 94);

    /* All of it comes back at the next start; nothing is written while nothing changes or while a file loads. */
    heard_capture = heard_cab = heard_mask = 0;
    frost_tuning_t kept = heard;
    memset(&heard, 0, sizeof(heard));
    fw_init();
    assert(!memcmp(&kept, &heard, sizeof(heard)) && value(17) == 94);
    assert(heard_capture == 3 && heard_cab == 1 && heard_mask == (FROST_NATIVE_BOTH | FROST_NATIVE_ECHO));
    uint8_t settings[2 * FROST_STORE_SECTOR];
    memcpy(settings, test_flash + FROST_STORE_SETTINGS, sizeof(settings));
    fw_foot_down();
    fw_foot_down();
    wait(3000);
    assert(!memcmp(settings, test_flash + FROST_STORE_SETTINGS, sizeof(settings)));
    busy = 1;
    fw_foot_down();
    wait(5000);
    assert(!memcmp(settings, test_flash + FROST_STORE_SETTINGS, sizeof(settings)));
    busy = 0;
    wait(20);
    assert(memcmp(settings, test_flash + FROST_STORE_SETTINGS, sizeof(settings)));

    /* The computer's side: only stored files can be chosen, and a removed one falls back to the built-in. */
    assert(!fw_param_set(0, 4) && !fw_param_set(1, 99) && !fw_param_set(2, FROST_NATIVE_ALL + 1) && !fw_param_set(3, 0));
    assert(!fw_param_set(17, 101) && !fw_param_set(16 + FROST_SETTINGS, 0) && fw_param_set(17, 12) && value(17) == 12);
    uint32_t none;
    assert(!fw_param_get(15, &none) && !fw_param_get(16 + FROST_SETTINGS, &none));
    assert(fw_param_set(0, 12) && fw_param_set(1, 0) && fw_param_set(2, FROST_NATIVE_ALL));
    wait(300);
    assert(heard_capture == 12 && !heard_cab && heard_mask == FROST_NATIVE_ALL);
    /* MIDI: channel 1 only, blocks 1 to 9, and settings scaled when they pass 127. */
    midi(0xB0, 9, 0);
    midi(0xB0, 1, 63);
    assert(heard_mask == (FROST_NATIVE_ALL & ~FROST_NATIVE_ECHO & ~FROST_NATIVE_GATE));
    midi(0xB1, 9, 127);
    midi(0x90, 9, 127);
    midi(0xB0, 0, 127);
    midi(0xB0, 100, 127);
    assert(heard_mask == (FROST_NATIVE_ALL & ~FROST_NATIVE_ECHO & ~FROST_NATIVE_GATE));
    midi(0xB0, 9, 64);
    midi(0xB0, 1, 127);
    assert(heard_mask == FROST_NATIVE_ALL);
    midi(0xB0, 40, 33);
    midi(0xB0, 41, 127);
    assert(value(17) == 33 && value(18) == 100);
    midi(0xB0, 90, 127);
    assert(value(16 + FROST_SET_TIME) == frost_setting[FROST_SET_TIME].most);
    midi(0xB0, 90, 0);
    assert(value(16 + FROST_SET_TIME) == 0);
    for (unsigned number = 0; number < 128; ++number)
        if (number >= 50 && number < 70)     /* NAM and CAB have no settings */
            midi(0xB0, number, 77);
    ble.state = BLE_CONNECTED;
    ble.midi_rx = 9;
    assert(value(64) == BLE_CONNECTED && value(72) == 9 && value(76) == 2 && value(78) == 41 &&
           !fw_param_set(64, 0) && !fw_param_get(84, &none));
    memset(test_flash + FROST_STORE_BASE, 0xff, FROST_STORE_CABS - FROST_STORE_BASE);
    fw_storage_changed();
    wait(300);
    assert(!heard_capture && !value(0));
    shot(directory, "all-on");

    /* Moving a block: POSITION on its page, a press takes it, a press puts it down. Nothing is heard before that. */
    assert(order_is("0123456789") && heard.order == FROST_ORDER_START);
    fw_para_hold();
    fw_para_turn(-20);
    fw_para_turn(3);                         /* DRV */
    fw_para_click();
    fw_para_turn(3);
    shot(directory, "position");
    fw_para_click();
    fw_para_turn(1);
    assert(order_is("0123456789") && heard.order == FROST_ORDER_START);
    shot(directory, "moving");
    fw_foot_down();                          /* still that block's bypass */
    assert(heard_mask == (FROST_NATIVE_ALL & ~FROST_NATIVE_DRIVE));
    fw_foot_down();
    fw_para_click();
    assert(order_is("0124536789") && heard.order == 0x03FAC688u);   /* past NAM and CAB in one step */
    fw_para_click();
    fw_para_turn(-1);
    fw_para_hold();                          /* dropped */
    assert(order_is("0124536789") && heard.order == 0x03FAC688u);
    fw_foot_down();                          /* the same block is still selected */
    assert(heard_mask == (FROST_NATIVE_ALL & ~FROST_NATIVE_DRIVE));
    fw_foot_down();
    fw_para_turn(1);                         /* the next place holds EQ now */
    fw_foot_down();
    assert(heard_mask == (FROST_NATIVE_ALL & ~FROST_NATIVE_EQ));
    fw_foot_down();
    fw_para_turn(-1);
    shot(directory, "moved");
    fw_para_click();
    fw_para_turn(9);
    fw_para_turn(-1);
    fw_para_click();
    fw_para_turn(50);                        /* the end */
    fw_para_click();
    assert(order_is("0124567893"));
    fw_para_click();
    fw_para_turn(-50);
    fw_para_click();
    assert(order_is("3012456789") && heard.order >> 24 == 4);
    midi(0xB0, 4, 0);                        /* a moved block keeps its numbers */
    assert(heard_mask == (FROST_NATIVE_ALL & ~FROST_NATIVE_DRIVE));
    midi(0xB0, 4, 127);
    midi(0xB0, 40, 44);
    assert(value(17) == 44);

    /* The computer puts a block at a place. NAM and CAB stay together. */
    assert(fw_param_set(14, 3) && order_is("0124567893"));
    assert(!fw_param_set(9, 9) && order_is("0124567893"));
    assert(fw_param_set(5, 4) && value(5) == 4 && value(6) == 5 && heard.order >> 24 == 0);
    assert(!fw_param_set(6, 0) && !fw_param_set(5, 5) && !fw_param_set(14, 4) && !fw_param_set(7, 10));
    assert(fw_param_set(14, 5) && value(13) == 4 && value(14) == 5 && heard.order >> 24 == 8);
    for (unsigned i = 0, seed = 5; i < 5000; ++i) {
        seed = seed * 1664525u + 1013904223u;
        unsigned place = (seed >> 16) % 10, block = (seed >> 24) % 11, seen = 0, nam = 0;
        uint32_t was = heard.order;
        if (fw_param_set(5 + place, block))
            assert(value(5 + place) == block);
        else
            assert(heard.order == was);
        for (unsigned at = 0; at < 10; ++at) {
            seen |= 1u << value(5 + at);
            nam = value(5 + at) == 4 ? at : nam;
        }
        assert(seen == 1023 && value(6 + nam) == 5 && frost_order_valid(heard.order) && heard.order >> 24 == nam);
    }
    wait(2500);
    uint32_t order = heard.order, places[10];
    for (unsigned at = 0; at < 10; ++at)
        places[at] = value(5 + at);
    assert(frost_settings_load(&saved) && saved.order == order);
    fw_init();
    assert(heard.order == order);
    for (unsigned at = 0; at < 10; ++at)
        assert(places[at] == value(5 + at));
    /* Saved before blocks could move, or damaged: the first order. Loading alone writes nothing. */
    for (unsigned i = 0; i < 2; ++i) {
        saved.order = i ? 0x04FAC689u : 0;
        assert(frost_settings_save(&saved));
        while (frost_settings_tidy() > 0) {
        }
        fw_init();
        assert(order_is("0123456789") && heard.order == FROST_ORDER_START && heard_mask == saved.mask);
    }
    fw_para_turn(-20);
    fw_para_turn(5);
    fault = 1;
    fw_para_turn(-1);
    shot(directory, "refused");
    assert(value(3) & 2);
    puts("controls               PARA picks files and turns settings, footswitch bypasses, choices are saved and restored");
    puts("moving                 POSITION and the computer move blocks, NAM and CAB stay together, the order is saved");
    puts("MIDI                   CC 1 to 9 switch blocks, CC 10 to 99 set their knobs, other messages do nothing");
    return 0;
}
