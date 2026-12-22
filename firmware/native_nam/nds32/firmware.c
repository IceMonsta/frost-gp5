#include "gp5_firmware.h"
#include "gp5_font.h"
#include "bt/ble.h"
#include "fonts/sans_12.h"
#include "display_color.h"
#include "boot_logo.h"
#include "../audio.h"
#include "native_audio.h"
#include "settings.h"
#include "storage.h"

/* The blocks, numbered in the order the sound passes them until one is moved. NAM and CAB have a file, the effects a page
 * of settings. */
enum { SLOTS = 10, SLOT_NAM = 4, SLOT_CAB = 5, ROW = 5, LINES = 4 };
static const struct {
    const char *name, *title;
    uint16_t stage;
    uint8_t file, first, count;
} slots[SLOTS] = {
    {"NG", "NOISE GATE", FROST_NATIVE_GATE, FROST_STORE_KINDS, FROST_SET_THRESHOLD, 1},
    {"WAH", "AUTO WAH", FROST_NATIVE_WAH, FROST_STORE_KINDS, FROST_SET_WAH_SENS, 3},
    {"CMP", "SQUASH COMP", FROST_NATIVE_COMP, FROST_STORE_KINDS, FROST_SET_COMP_SENS, 2},
    {"DRV", "SCREAM", FROST_NATIVE_DRIVE, FROST_STORE_KINDS, FROST_SET_DRIVE, 3},
    {"NAM", 0, FROST_NATIVE_MODEL, FROST_STORE_CAPTURE, 0, 0},
    {"CAB", 0, FROST_NATIVE_CAB, FROST_STORE_CAB, 0, 0},
    {"EQ", "3-BAND EQ", FROST_NATIVE_EQ, FROST_STORE_KINDS, FROST_SET_LOW, 3},
    {"CHO", "CHORUS", FROST_NATIVE_CHORUS, FROST_STORE_KINDS, FROST_SET_RATE, 3},
    {"DLY", "DELAY", FROST_NATIVE_ECHO, FROST_STORE_KINDS, FROST_SET_TIME, 3},
    {"REV", "REVERB", FROST_NATIVE_REVERB, FROST_STORE_KINDS, FROST_SET_DECAY, 3},
};

static uint16_t screen[GP5_SCREEN_W * GP5_SCREEN_H];
static unsigned selected = SLOT_NAM, page, row, editing, enabled = FROST_NATIVE_START, render_needed = 1;
static unsigned band, boot_complete, ready, link_active;
static uint32_t boot_until, last_block, last_live;
static unsigned choice[FROST_STORE_KINDS];   /* file slots of NAM and CAB, 0 = built in */
static unsigned select_pending, save_pending, shown_state;
static uint32_t select_at, save_at;
static uint8_t value[FROST_STORED_VALUES];   /* effect settings, see settings.h */
static uint32_t last_turn;
static uint8_t chain[SLOTS], preview[SLOTS];  /* block at each place; preview: while a block is being moved */
static frost_settings_t stored = {.mask = FROST_NATIVE_START};   /* what the next start would use */

enum { SELECT_MS = 250, SAVE_MS = 2000, FAST_MS = 50, FAST_STEPS = 5 };
/* Values the computer can read and set with the platform's commands 7E 11 and 7E 10. */
enum { VALUE_CAPTURE, VALUE_CAB, VALUE_STAGES, VALUE_STATE, VALUE_STORE, VALUES, VALUE_PLACES = VALUES,
       VALUE_SETTINGS = 16, VALUE_RADIO = 64 };
_Static_assert(VALUE_PLACES + SLOTS <= VALUE_SETTINGS, "Places reach the settings");

/* The patched flash driver's longest hold of the interrupts (tools/build_native_nam.py) and its suspended slices. */
extern volatile uint32_t gp5_flash_hold_worst, gp5_flash_windows;

static unsigned place_of(const uint8_t *list, unsigned block)
{
    unsigned place = 0;
    while (list[place] != block)
        ++place;
    return place;
}

/* Puts a block at a place, the others closing up behind it. NAM and CAB move together. Returns 0 and changes nothing when an
 * effect would come between them. */
static int move_block(uint8_t *list, unsigned block, unsigned place)
{
    uint8_t rest[SLOTS];
    unsigned pair = block == SLOT_NAM || block == SLOT_CAB, count = 0, next = 0;
    if (block == SLOT_CAB) {
        if (!place)
            return 0;
        --place;
    }
    if (block >= SLOTS || place + pair >= SLOTS)
        return 0;
    for (unsigned i = 0; i < SLOTS; ++i)
        if (list[i] != block && !(pair && (list[i] == SLOT_NAM || list[i] == SLOT_CAB)))
            rest[count++] = list[i];
    if (!pair && place < count && rest[place] == SLOT_CAB)
        return 0;
    for (unsigned i = 0; i < SLOTS; ++i) {
        if (i == place)
            list[i] = pair ? SLOT_NAM : (uint8_t)block;
        else if (pair && i == place + 1)
            list[i] = SLOT_CAB;
        else
            list[i] = rest[next++];
    }
    return 1;
}

/* order.h numbers the effects like the blocks, without NAM and CAB. */
static uint32_t order_word(void)
{
    uint32_t order = 0;
    unsigned at = 0;
    for (unsigned place = 0; place < SLOTS; ++place) {
        unsigned block = chain[place];
        if (block == SLOT_NAM)
            order |= at << 24;
        else if (block != SLOT_CAB)
            order |= (block < SLOT_NAM ? block : block - 2) << 3 * at++;
    }
    return order;
}

static void use_order(uint32_t order)
{
    unsigned place = 0;
    for (unsigned at = 0; at <= FROST_FX; ++at) {
        if (at == frost_order_front(order)) {
            chain[place++] = SLOT_NAM;
            chain[place++] = SLOT_CAB;
        }
        if (at < FROST_FX) {
            unsigned effect = frost_order_at(order, at);
            chain[place++] = (uint8_t)(effect < SLOT_NAM ? effect : effect + 2);
        }
    }
}

static void tune(void)
{
    frost_tuning_t tuning;
    frost_tuning_make(value, &tuning);
    tuning.order = order_word();
    frost_native_tune(&tuning);
}

void fw_init(void)
{
    frost_store_scan();
    frost_settings_load(&stored);
    enabled = stored.mask & FROST_NATIVE_ALL;
    choice[FROST_STORE_CAPTURE] = stored.capture;
    choice[FROST_STORE_CAB] = stored.cab;
    for (unsigned i = 0; i < FROST_SETTINGS; ++i)
        value[i] = i < stored.count && stored.value[i] <= frost_setting[i].most ? stored.value[i] : frost_setting[i].initial;
    if (!frost_order_valid(stored.order))
        stored.order = FROST_ORDER_START;
    use_order(stored.order);
    tune();
    frost_native_enable(enabled);
    ready = (unsigned)frost_native_start(stored.capture, stored.cab);
    gp5_bt_set_enabled(1);
}

/* A setting changed: heard at once, a file after a short rest of the knob, saved two seconds after the last change. */
static void changed(unsigned file)
{
    frost_native_enable(enabled);
    if (file) {
        select_pending = 1;
        select_at = gp5_ms() + SELECT_MS;
    }
    save_pending = 1;
    save_at = gp5_ms() + SAVE_MS;
    render_needed = 1;
}

/* OFF, the built-in file, then the stored files in slot order. */
static void turn_file(unsigned kind, unsigned bit, int detents)
{
    for (; detents > 0; --detents) {
        if (enabled & bit)
            choice[kind] = frost_store_next(kind, choice[kind], 1);
        else
            choice[kind] = 0;
        enabled |= bit;
    }
    for (; detents < 0; ++detents) {
        if (choice[kind])
            choice[kind] = frost_store_next(kind, choice[kind], -1);
        else
            enabled &= ~bit;
    }
}

static void set_setting(unsigned setting, unsigned wanted)
{
    value[setting] = (uint8_t)wanted;
    tune();
    changed(0);
}

/* Single steps; a quickly turned knob moves further. */
static void turn_setting(unsigned setting, int detents)
{
    uint32_t now = gp5_ms();
    int next = value[setting] + detents * (now - last_turn < FAST_MS ? FAST_STEPS : 1);
    last_turn = now;
    set_setting(setting, next < 0 ? 0u : next > frost_setting[setting].most ? frost_setting[setting].most : (unsigned)next);
}

/* On an effect's page: its settings, POSITION, BACK. */
static unsigned moving(void)
{
    return page && editing && row == slots[selected].count;
}

void fw_para_turn(int detents)
{
    if (!detents)
        return;
    if (moving()) {                          /* a preview; NAM and CAB are passed in one step */
        for (int way = detents < 0 ? -1 : 1; detents; detents -= way) {
            int place = (int)place_of(preview, selected) + way;
            while (place >= 0 && place < SLOTS && !move_block(preview, selected, (unsigned)place))
                place += way;
        }
    } else if (page && editing) {
        turn_setting(slots[selected].first + row, detents);
    } else if (page) {
        int next = (int)row + detents;
        row = next < 0 ? 0u : next > slots[selected].count + 1 ? slots[selected].count + 1u : (unsigned)next;
    } else if (editing) {
        turn_file(slots[selected].file, slots[selected].stage, detents);
        changed(1);
    } else {
        int place = (int)place_of(chain, selected) + detents;
        selected = chain[place < 0 ? 0 : place >= SLOTS ? SLOTS - 1 : place];
    }
    render_needed = 1;
}

void fw_para_click(void)
{
    if (!page && slots[selected].count) {
        page = 1;
        row = 0;
    } else if (page && row > slots[selected].count) {
        page = 0;
    } else {
        unsigned moved = moving();
        for (unsigned place = 0; place < SLOTS; ++place) {
            if (moved)
                chain[place] = preview[place];
            else
                preview[place] = chain[place];
        }
        editing ^= 1u;
        if (moved) {
            tune();
            changed(0);
        }
    }
    render_needed = 1;
}

/* From anywhere back to the chain. A move that was not confirmed is dropped. */
void fw_para_hold(void)
{
    page = editing = 0;
    render_needed = 1;
}

void fw_foot_down(void)
{
    enabled ^= slots[selected].stage;
    changed(0);
}

/* USB or Bluetooth, channel 1, numbered as in regular Frost: CC 1 to 9 switch a block of the chain, CC 10 to 99 are
 * 10 * block + setting. A block keeps its numbers when it moves. REV is the tenth, so it has none of its own there. */
void fw_midi(const uint8_t *message, unsigned length)
{
    if (length != 3 || message[0] != 0xB0)
        return;
    unsigned number = message[1], amount = message[2] & 127u;
    if (number >= 1 && number <= 9) {
        unsigned bit = slots[number - 1].stage, wanted = amount >= 64 ? enabled | bit : enabled & ~bit;
        if (wanted != enabled) {
            enabled = wanted;
            changed(0);
        }
    } else if (number >= 10 && number <= 99 && number % 10 < slots[number / 10 - 1].count) {
        unsigned setting = slots[number / 10 - 1].first + number % 10, most = frost_setting[setting].most;
        unsigned wanted = most > 127 ? (most * amount + 63) / 127 : amount > most ? most : amount;
        if (wanted != value[setting])
            set_setting(setting, wanted);
    }
}

/* The computer wrote or erased files. */
void fw_storage_changed(void)
{
    frost_store_scan();
    for (unsigned kind = 0; kind < FROST_STORE_KINDS; ++kind)
        if (choice[kind] && !frost_store_crc(kind, choice[kind]))
            choice[kind] = 0;
    changed(1);
}

int fw_param_get(uint32_t id, uint32_t *answer)
{
    const uint32_t values[VALUES] = {
        choice[FROST_STORE_CAPTURE], choice[FROST_STORE_CAB], enabled,
        /* bit 0: loading, bits 1 and 2: NAM or CAB file refused, bit 3: not saved yet */
        frost_native_busy() | select_pending | frost_native_fault() << 1 | save_pending << 3, FROST_STORE_VERSION,
    };
    if (id >= VALUE_SETTINGS && id < VALUE_SETTINGS + FROST_SETTINGS) {
        *answer = value[id - VALUE_SETTINGS];
        return 1;
    }
    if (id >= VALUE_PLACES && id < VALUE_PLACES + SLOTS) {
        *answer = chain[id - VALUE_PLACES];
        return 1;
    }
    const uint32_t radio[] = {
        ble.state, ble.events, ble.missed, ble.late, ble.errors, ble.connects, ble.disconnects, ble.interval,
        ble.midi_rx, ble.port_drop, ble.stalls, ble.last_reason,
        gp5_flash_hold_worst / GP5_CTL_MHZ, gp5_flash_windows,
        frost_ble_worst_us, frost_ble_empty, ble.conn_req, ble.not_ours, ble.rx_err, frost_ble_request_us,
    };
    if (id >= VALUE_RADIO && id < VALUE_RADIO + sizeof(radio) / sizeof(radio[0])) {
        *answer = radio[id - VALUE_RADIO];
        return 1;
    }
    if (id >= VALUES)
        return 0;
    *answer = values[id];
    return 1;
}

int fw_param_set(uint32_t id, uint32_t wanted)
{
    if (id >= VALUE_SETTINGS && id < VALUE_SETTINGS + FROST_SETTINGS) {
        if (wanted > frost_setting[id - VALUE_SETTINGS].most)
            return 0;
        set_setting(id - VALUE_SETTINGS, wanted);
        return 1;
    }
    if (id >= VALUE_PLACES && id < VALUE_PLACES + SLOTS) {   /* the block that goes to this place */
        if (!move_block(chain, wanted < SLOTS ? wanted : SLOTS, id - VALUE_PLACES))
            return 0;
        if (moving())
            editing = 0;                     /* its preview is out of date */
        tune();
        changed(0);
        return 1;
    }
    if (id == VALUE_CAPTURE || id == VALUE_CAB) {
        unsigned kind = id == VALUE_CAPTURE ? FROST_STORE_CAPTURE : FROST_STORE_CAB;
        if (wanted && !frost_store_crc(kind, wanted))
            return 0;
        choice[kind] = wanted;
    } else if (id == VALUE_STAGES && wanted <= FROST_NATIVE_ALL) {
        enabled = wanted;
    } else {
        return 0;
    }
    changed(id != VALUE_STAGES);
    return 1;
}

void fw_tick(void)
{
    uint32_t blocks = frost_native_blocks(), now = gp5_ms();
    if (select_pending && (int32_t)(now - select_at) >= 0) {
        select_pending = 0;
        frost_native_select(choice[FROST_STORE_CAPTURE], choice[FROST_STORE_CAB]);
    }
    if (ready)
        frost_native_poll();
    unsigned state = frost_native_busy() | frost_native_fault() << 1;
    if (state != shown_state) {
        shown_state = state;
        render_needed = 1;
    }
    int writing = frost_settings_tidy();
    if (writing < 0)
        stored.mask = ~0u;                               /* not saved: the next change saves again */
    if (save_pending && writing <= 0 && !(state & 1u) && !select_pending && (int32_t)(now - save_at) >= 0) {
        frost_settings_t settings = {enabled, choice[FROST_STORE_CAPTURE], choice[FROST_STORE_CAB], FROST_SETTINGS, {0},
                                     order_word()};
        unsigned same = settings.mask == stored.mask && settings.capture == stored.capture &&
                        settings.cab == stored.cab && settings.order == stored.order;
        for (unsigned i = 0; i < FROST_SETTINGS; ++i) {
            settings.value[i] = value[i];
            same &= value[i] == (i < stored.count ? stored.value[i] : frost_setting[i].initial);
        }
        save_pending = 0;
        if (!same && frost_settings_save(&settings))
            stored = settings;
    }
    if (blocks != last_block) {
        last_block = blocks;
        last_live = now;
    }
    unsigned live = blocks && now - last_live < 100u;
    if (link_active != live) {
        link_active = live;
        render_needed = 1;
    }
}

static void fill(int x, int y, int w, int h, uint16_t color)
{
    for (int row = y; row < y + h; ++row)
        for (int col = x; col < x + w; ++col)
            screen[row * GP5_SCREEN_W + col] = color;
}

static void label(int x, int y, const char *text, uint32_t color)
{
    gp5_draw_text(screen, GP5_SCREEN_W, GP5_SCREEN_H, x, y, &gp5_font_sans_12, text, color);
}

/* "03 NAME", shortened to the screen. */
static void file_label(int x, int y, unsigned kind, uint32_t color)
{
    char text[4 + FROST_NAME];
    const char *name = frost_store_name(kind, choice[kind]);
    unsigned length = 0;
    if (choice[kind]) {
        text[length++] = (char)('0' + choice[kind] / 10);
        text[length++] = (char)('0' + choice[kind] % 10);
        text[length++] = ' ';
    }
    while (*name && length < sizeof(text) - 1)
        text[length++] = *name++;
    text[length] = 0;
    while (length && x + gp5_text_width(&gp5_font_sans_12, text) > GP5_SCREEN_W - 4)
        text[--length] = 0;
    label(x, y, text, color);
}

/* "3/10" */
static void place_text(const uint8_t *list, char text[12])
{
    unsigned place = place_of(list, selected) + 1;
    if (place >= 10)
        *text++ = '1';
    *text++ = (char)('0' + place % 10);
    *text++ = '/';
    *text++ = '1';
    *text++ = '0';
    *text = 0;
}

static void label_right(int x, int y, const char *text, uint32_t color)
{
    label(x - gp5_text_width(&gp5_font_sans_12, text), y, text, color);
}

/* One effect: its settings with their values, POSITION, BACK. Four lines fit; the rest scrolls. */
static void render_page(uint32_t ink, uint32_t blue)
{
    const char *state = enabled & slots[selected].stage ? "ON" : "OFF";
    label(5, 1, slots[selected].title, ink);
    label_right(GP5_SCREEN_W - 5, 1, state, enabled & slots[selected].stage ? blue : 0x7F93B0);
    unsigned top = row < LINES ? 0 : row - LINES + 1;
    for (unsigned line = top; line <= slots[selected].count + 1u && line < top + LINES; ++line) {
        int y = 17 + 16 * (int)(line - top);
        unsigned at = line == row;
        if (at) {
            fill(0, y, GP5_SCREEN_W, 15, gp5_color(editing ? blue : 0x4F719E));
            fill(1, y + 1, GP5_SCREEN_W - 2, 13, gp5_color(0x0C244C));
        }
        if (line > slots[selected].count) {
            label(5, y, "BACK", ink);
            break;
        }
        char text[12];
        if (line == slots[selected].count) {
            place_text(chain, text);
            label(5, y, "POSITION", ink);
            label_right(GP5_SCREEN_W - 5, y, text, ink);
            continue;
        }
        frost_setting_text(slots[selected].first + line, value[slots[selected].first + line], text);
        label(5, y, frost_setting[slots[selected].first + line].name, ink);
        label_right(GP5_SCREEN_W - 5, y, text, at && editing ? blue : ink);
    }
}

static void render(void)
{
    const uint32_t ink = 0xE7F1FF, blue = 0x289CFF;
    fill(0, 0, GP5_SCREEN_W, GP5_SCREEN_H, gp5_color(0x060C18));
    if (page && !moving()) {
        render_page(ink, blue);
        return;
    }
    label(5, 2, "FROST", ink);
    label(111, 2, "48 kHz", blue);
    for (unsigned place = 0; place < SLOTS; ++place) {
        /* A block that is on has a bar under its name; one that is off is dim. */
        unsigned slot = (moving() ? preview : chain)[place], on = enabled & slots[slot].stage;
        int x = 1 + 32 * (int)(place % ROW), y = 18 + 21 * (int)(place / ROW);
        fill(x, y, 30, 19, gp5_color(slot == selected ? blue : 0x4F719E));
        fill(x + 1, y + 1, 28, 17, gp5_color(slot == selected ? 0x0C244C : 0x060C18));
        label(x + (30 - gp5_text_width(&gp5_font_sans_12, slots[slot].name)) / 2, y + 1, slots[slot].name,
              on ? ink : 0x7F93B0);
        if (on)
            fill(x + 4, y + 15, 22, 2, gp5_color(blue));
    }
    unsigned bit = slots[selected].stage, kind = slots[selected].file, file = kind < FROST_STORE_KINDS;
    const char *status = !ready ? "MODEL ERROR" : !link_active ? "WAITING FOR DSP" :
                         file && (shown_state >> 1 & (1u << kind)) ? "FILE REFUSED" :
                         file && editing && !(enabled & bit) ? "OFF" : file ? 0 : slots[selected].title;
    if (editing)
        fill(0, 61, GP5_SCREEN_W, 1, gp5_color(blue));
    if (moving()) {
        char text[12];
        place_text(preview, text);
        label(5, 64, "POSITION", blue);
        label_right(GP5_SCREEN_W - 5, 64, text, blue);
        return;
    }
    if (!status) {
        file_label(5, 64, kind, editing ? blue : ink);
        return;
    }
    label(5, 64, status, ink);
    if (status == slots[selected].title) {
        label_right(GP5_SCREEN_W - 5, 64, enabled & bit ? "ON" : "OFF", ink);
    }
}

int fw_draw(int force)
{
    if (!boot_complete) {
        if (band < GP5_SCREEN_H) {
            gp5_blit(0, band, GP5_SCREEN_W, 8, frost_boot_pixels + band * GP5_SCREEN_W);
            band += 8;
            return 1;
        }
        if (!boot_until)
            boot_until = gp5_ms() + 900;
        if ((int32_t)(gp5_ms() - boot_until) < 0)
            return 1;
        boot_complete = 1;
        force = 1;
    }
    if (force || render_needed) {
        render();
        render_needed = 0;
        band = 0;
    }
    if (band >= GP5_SCREEN_H)
        return 0;
    gp5_blit(0, band, GP5_SCREEN_W, 8, screen + band * GP5_SCREEN_W);
    band += 8;
    return band < GP5_SCREEN_H;
}
