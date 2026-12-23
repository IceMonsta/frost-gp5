/* The controller's flash on the computer: programming clears bits, erasing sets a sector, and power can fail. */
#ifndef FROST_TEST_FLASH_H
#define FROST_TEST_FLASH_H
#include <stdint.h>
#include <string.h>

enum { TEST_FLASH_BYTES = 0x200000 };
__attribute__((weak, aligned(4))) uint8_t test_flash[TEST_FLASH_BYTES];
__attribute__((weak)) long test_flash_power = -1;        /* words and erases until the power fails, -1 = never */
__attribute__((weak)) unsigned test_flash_erases;

__attribute__((weak)) const volatile uint32_t *frost_test_flash_at(uint32_t address)
{
    return (const volatile uint32_t *)(const void *)(test_flash + address);
}

__attribute__((weak)) int gp5_flash_erase(uint32_t address)
{
    if (!test_flash_power)
        return -1;
    if (test_flash_power > 0)
        --test_flash_power;
    ++test_flash_erases;
    memset(test_flash + address, 0xff, 0x1000);
    return 0;
}

__attribute__((weak)) int gp5_flash_program(uint32_t address, const uint32_t *source, unsigned bytes)
{
    for (unsigned i = 0; i < bytes / 4; ++i) {
        uint32_t word;
        if (!test_flash_power)
            return -1;
        if (test_flash_power > 0)
            --test_flash_power;
        memcpy(&word, test_flash + address + 4 * i, 4);
        word &= source[i];
        memcpy(test_flash + address + 4 * i, &word, 4);
    }
    return 0;
}

/* An erase or a write in the background: the erased sector holds nonsense, the write is half done, until the last of a
 * few pieces. */
__attribute__((weak)) uint32_t test_flash_erasing, test_flash_writing;
__attribute__((weak)) const uint32_t *test_flash_source;
__attribute__((weak)) unsigned test_flash_left, test_flash_pieces;

__attribute__((weak)) int gp5_flash_erase_begin(uint32_t address, uint32_t budget_us)
{
    (void)budget_us;
    if (!test_flash_power)
        return -1;
    for (unsigned i = 0; i < 0x1000; ++i)
        test_flash[address + i] |= (uint8_t)(i * 151 + (i >> 5));
    test_flash_erasing = address;
    test_flash_pieces = 5;
    return 1;
}

__attribute__((weak)) int gp5_flash_program_begin(uint32_t address, const uint32_t *source, unsigned bytes,
                                                  uint32_t budget_us)
{
    unsigned half = bytes / 8 * 4;
    (void)budget_us;
    if (address / 256 != (address + bytes - 1) / 256 || gp5_flash_program(address, source, half))
        return -1;
    test_flash_writing = address + half;
    test_flash_source = source + half / 4;
    test_flash_left = bytes - half;
    test_flash_pieces = 3;
    return 1;
}

__attribute__((weak)) int gp5_flash_service(uint32_t budget_us)
{
    (void)budget_us;
    if ((test_flash_erasing || test_flash_writing) && --test_flash_pieces)
        return 1;
    if (test_flash_erasing)
        gp5_flash_erase(test_flash_erasing);
    if (test_flash_writing)
        gp5_flash_program(test_flash_writing, test_flash_source, test_flash_left);
    test_flash_erasing = test_flash_writing = 0;
    return 0;
}
#endif
