#ifndef ND_METERING_TEST_HIL_SNAPSHOT_H
#define ND_METERING_TEST_HIL_SNAPSHOT_H

#ifdef TEST_HIL
#include <stddef.h>
#include <stdint.h>

#define ND_TEST_HIL_LCD_WORDS 20u

static inline uint32_t nd_test_hil_crc32(const uint8_t *data, size_t length)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t index;

    for (index = 0u; index < length; index++) {
        uint8_t bit;
        crc ^= (uint32_t)data[index];
        for (bit = 0u; bit < 8u; bit++) {
            crc = (crc & 1u) != 0u
                      ? (crc >> 1) ^ 0xEDB88320u
                      : crc >> 1;
        }
    }
    return ~crc;
}

static inline uint32_t nd_test_hil_lcd_crc32(
    const volatile uint32_t *framebuffer, size_t words)
{
    uint8_t bytes[ND_TEST_HIL_LCD_WORDS * 4u];
    size_t count = words < ND_TEST_HIL_LCD_WORDS ? words : ND_TEST_HIL_LCD_WORDS;
    size_t index;

    for (index = 0u; index < count; index++) {
        uint32_t word = framebuffer[index];
        bytes[index * 4u] = (uint8_t)(word & 0xFFu);
        bytes[index * 4u + 1u] = (uint8_t)((word >> 8) & 0xFFu);
        bytes[index * 4u + 2u] = (uint8_t)((word >> 16) & 0xFFu);
        bytes[index * 4u + 3u] = (uint8_t)((word >> 24) & 0xFFu);
    }
    return nd_test_hil_crc32(bytes, count * 4u);
}
#endif

#endif
