/* The Bluetooth interrupts of the built driver, on a pretend radio: a connection request must never hold up the sound. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bt/ble.h"

#define RXN 8u
#define RXD(n) (0x33Au + 12u * (n))
#define RXBUF(n) (0x73Eu + 0x104u * (n))
#define EM8(at) (*(volatile uint8_t *)(memory + (at)))
#define EM16(at) (*(volatile uint16_t *)(memory + (at)))
#define NDS32_SR_PFMC0 0
#define tr(code, value) ((void)0)
#define BLE 0u
#define BT 0x40u
#define R32(at) registers[(at) / 4]
#define SLOT (625u * GP5_CTL_MHZ)

static _Alignas(4) uint8_t memory[0x1000];
static volatile uint32_t registers[64];
struct ble_state ble;
static struct { uint8_t rxi, got_rx, ever_rx; } cn;
static struct { uint32_t slot; uint8_t pending; } ev;
static uint32_t req_wait_us, clock_now, arrives_at, timer, gave_wait;
static uint8_t late[34], *late_at;
static unsigned started, heard, armed;

static uint32_t __nds32__mfsr(int which)
{
    (void)which;
    clock_now += 32;
    if (late_at && clock_now >= arrives_at) {
        memcpy(late_at, late, sizeof late);
        late_at = 0;
    }
    return clock_now;
}
static uint32_t slot_now(void) { return clock_now / SLOT; }
static int32_t slot_diff(uint32_t a, uint32_t b) { return (int32_t)(a - b); }
static void fine_timer(uint32_t slot) { timer = slot; }
static void clear_entry(void) {}
static void adv_schedule(uint32_t after) { ev.slot = after + 160; ev.pending = 1; timer = ev.slot - 8; }
static void arm_now(void) { assert(slot_diff(ev.slot, slot_now()) <= 8); ev.pending = 0; timer = 0; ++armed; }
static void conn_after_event(int ran) { (void)ran; }
static void tx_service(void) {}
static void conn_start(const uint8_t *p)
{
    if (p[12] == 0x71 && p[22] == 24) {
        ++started;
        gave_wait = req_wait_us;
        ble.state = BLE_CONNECTED;
    } else {
        adv_schedule(slot_now());
    }
}
static void ll_ctrl(const uint8_t *p, unsigned n) { (void)p; (void)n; ++heard; }
static void l2cap(const uint8_t *p, unsigned n) { (void)p; (void)n; ++heard; }
#include "ble_receive.h"

static unsigned next, longest;
/* header < 0: the radio left the header as it was. */
static void packet(int header, unsigned status, const uint8_t *payload, unsigned length, unsigned delay_us)
{
    unsigned at = RXD(next), buffer = RXBUF(next);
    next = (next + 1) % RXN;
    EM16(at + 8) = (uint16_t)buffer;
    EM16(at + 2) = (uint16_t)status;
    if (header >= 0)
        EM16(at + 4) = (uint16_t)header;
    if (delay_us) {
        memcpy(late, payload, sizeof late);
        late_at = memory + buffer;
        arrives_at = clock_now + delay_us * GP5_CTL_MHZ;
    } else if (payload) {
        memcpy(memory + buffer, payload, length);
    }
    EM16(at) |= 0x8000;
}
static void interrupt(void (*handler)(void))
{
    uint32_t start = clock_now;
    handler();
    unsigned us = (clock_now - start) / GP5_CTL_MHZ;
    longest = us > longest ? us : longest;
}
/* One advertising event ends; then the timer runs until the next one is armed or a connection starts. */
static void event_end(void)
{
    unsigned was = armed;
    ev.pending = 0;
    timer = 0;
    registers[(BLE + 0x10) / 4] = 1u << 3;
    interrupt(gp5_ble_irq);
    registers[(BT + 0x10) / 4] = 0x200;
    for (unsigned n = 0; n < 3 && timer && ble.state == BLE_ADVERTISING; ++n) {
        while (slot_now() < timer)
            (void)__nds32__mfsr(0);
        interrupt(gp5_bt_irq);
    }
    if (ble.state == BLE_ADVERTISING)
        assert(!ev.pending && armed == was + 1);
    for (unsigned n = 0; n < RXN; ++n)
        assert(!(EM16(RXD(n)) & 0x8000));
    assert(cn.rxi == next);
}
static void advertise(void) { ble.state = BLE_ADVERTISING; }

int main(void)
{
    enum { REQUEST = 34 << 8 | 5, SCAN = 12 << 8 | 3 };
    uint8_t request[34] = {0}, scan[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    request[12] = 0x71;
    request[22] = 24;

    /* A real request connects at once, or at the second look when its payload is late; its timing is told right. */
    for (unsigned delay = 0; delay <= 600; delay += 5) {
        advertise();
        uint32_t ended = clock_now;
        packet(REQUEST, 0, request, 34, delay);
        event_end();
        assert(started == 1 + delay / 5 && !frost_ble_empty && frost_ble_request_us == gave_wait);
        assert(gave_wait <= (clock_now - ended) / GP5_CTL_MHZ && gave_wait + 5 >= (clock_now - ended) / GP5_CTL_MHZ);
        assert(delay > 15 || gave_wait < 20);
    }

    /* Every buffer has now held a request; a later packet with nothing new in it is not one. */
    unsigned before = started;
    longest = 0;
    advertise();
    for (unsigned n = 0; n < 2 * RXN; ++n) {
        packet(-1, 0, scan, 12, 0);
        event_end();
        packet(REQUEST, 1u << (1 + n % 4), 0, 0, 0);
        event_end();
    }
    assert(longest < 5 && started == before && !frost_ble_empty && ble.rx_err == 2 * RXN);

    /* Requests to others, three in one event as on the pedal: advertising goes on and nothing is held up. */
    longest = 0;
    for (unsigned n = 0; n < 20; ++n) {
        for (unsigned k = 0; k < 3; ++k)
            packet(REQUEST, 0, 0, 0, 0);
        event_end();
    }
    assert(longest < 25 && frost_ble_empty == 60 && started == before);

    /* A readable request to another device first: the next advertisement still waits for its own time. */
    uint8_t other[34] = {0};
    other[12] = 0x55;
    other[22] = 24;
    packet(REQUEST, 0, other, 34, 0);
    packet(REQUEST, 0, 0, 0, 0);
    event_end();

    /* The same before a real request with a late payload: it still connects. */
    packet(REQUEST, 0, 0, 0, 0);
    packet(SCAN, 0, scan, 12, 0);
    packet(REQUEST, 0, request, 34, 200);
    event_end();
    assert(started == before + 1 && longest < 25);

    /* Connected: data still gets through, an empty window is nothing. */
    packet(9 << 8 | 2, 0, scan, 9, 0);
    packet(6 << 8 | 3, 0, scan, 6, 0);
    event_end();
    assert(heard == 2 && cn.ever_rx);
    packet(-1, 0, 0, 0, 0);
    event_end();
    assert(heard == 2);
    printf("Bluetooth interrupts: late requests connect, requests to others hold the sound %u us at most: OK\n", longest);
    return 0;
}
