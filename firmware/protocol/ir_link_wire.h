#ifndef FROST_IR_LINK_WIRE_H
#define FROST_IR_LINK_WIRE_H
/* The NAM and the cabinet run on the control processor (docs/Build%20Firmware.md). The DSP (SPI master) and the
 * controller (SPI slave + DMA) exchange one frame each way per audio block over SPI 1, framed as OpenGP5 0.5.5's audio
 * link: [sync word][264 words][FROST_IRL_PAD zero bytes]. The receiver looks for the other side's sync word in the
 * first PAD+1 byte positions (the slave keeps a few bytes queued between exchanges). The words are described in
 * firmware/dsp/nam_link.h and firmware/controller/nam_audio.h; a reply whose tag is not the block of four blocks ago
 * is refused. Both sides include this header. */
#define FROST_IRL_SYNC_D 0xC0DE5A17u   /* DSP -> controller (as OpenGP5) */
#define FROST_IRL_SYNC_N 0xC0DE5A71u   /* controller -> DSP */
#define FROST_IRL_PAD 32u
/* DSP command (controller -> DSP over the UART link) before a hand-over to the
 * factory loader: stop the SPI exchanges and release SPI 1 (OpenGP5 0x7F05). */
#define FROST_IRL_QUIET_COMMAND 0x7f4eu /* 4D is quick preset recall. */
#define FROST_IRL_STATUS 0u
#define FROST_IRL_LOADER_QUIET 1u
#define FROST_IRL_FLASH_PAUSE 2u
#define FROST_IRL_FLASH_RESUME 3u
#endif
