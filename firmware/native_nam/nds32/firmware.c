#include "gp5_firmware.h"
#include "gp5_font.h"
#include "fonts/sans_12.h"
#include "display_color.h"
#include "boot_logo.h"
#include "../audio.h"

int frost_native_start(void);
void frost_native_enable(unsigned mask);
uint32_t frost_native_blocks(void);

/* Chain order. A slot's index is its bit in the FROST_NATIVE_* mask. */
enum { SLOTS = 4 };
static const char *const slot_names[SLOTS] = {"NAM", "CAB", "DLY", "REV"};
static const char *const slot_hints[SLOTS] = {
    "NAM A2   PARA: EDIT", "CAB IR   PARA: EDIT", "DELAY   PARA: EDIT", "REVERB   PARA: EDIT",
};

static uint16_t screen[GP5_SCREEN_W * GP5_SCREEN_H];
static unsigned selected, editing, enabled = FROST_NATIVE_START, render_needed = 1;
static unsigned band, boot_complete, ready, link_active;
static uint32_t boot_until, last_block, last_live;

void fw_init(void)
{
    ready = frost_native_start();
}

void fw_para_turn(int detents)
{
    if (!detents)
        return;
    if (editing) {
        unsigned bit = 1u << selected;
        enabled = detents > 0 ? enabled | bit : enabled & ~bit;
        frost_native_enable(enabled);
    } else {
        int slot = (int)selected + detents;
        selected = slot < 0 ? 0u : slot >= SLOTS ? SLOTS - 1u : (unsigned)slot;
    }
    render_needed = 1;
}

void fw_para_click(void)
{
    editing ^= 1u;
    render_needed = 1;
}

void fw_foot_down(void)
{
    enabled ^= 1u << selected;
    frost_native_enable(enabled);
    render_needed = 1;
}

void fw_tick(void)
{
    uint32_t blocks = frost_native_blocks(), now = gp5_ms();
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

static void render(void)
{
    const uint32_t ink = 0xE7F1FF, blue = 0x289CFF;
    fill(0, 0, GP5_SCREEN_W, GP5_SCREEN_H, gp5_color(0x060C18));
    label(5, 2, "FROST", ink);
    label(111, 2, "48 kHz", blue);
    for (unsigned slot = 0; slot < SLOTS; ++slot) {
        const char *state = (enabled & (1u << slot)) ? "ON" : "OFF";
        int x = 3 + 39 * (int)slot;
        uint32_t edge = slot == selected ? blue : 0x4F719E;
        fill(x, 21, 37, 33, gp5_color(edge));
        fill(x + 1, 22, 35, 31, gp5_color(slot == selected ? 0x0C244C : 0x060C18));
        label(x + (37 - gp5_text_width(&gp5_font_sans_12, slot_names[slot])) / 2, 24, slot_names[slot], ink);
        label(x + (37 - gp5_text_width(&gp5_font_sans_12, state)) / 2, 38, state, ink);
    }
    const char *status = !ready ? "MODEL ERROR" : !link_active ? "WAITING FOR DSP" :
                         editing ? "TURN TO SET ON/OFF" : slot_hints[selected];
    label(5, 63, status, ink);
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
