#ifndef ND_INFRA_DRIVERS_DISPLAY_SSD1306_H
#define ND_INFRA_DRIVERS_DISPLAY_SSD1306_H

#include <stdint.h>

#define ND_SSD1306_STORAGE_BYTES 256u
#define ND_SSD1306_CHUNK_MAX 16u

typedef struct {
    void *ctx;
    int (*write_cmd)(void *ctx, uint8_t cmd);
    int (*write_data)(void *ctx, const uint8_t *data, uint8_t len);
} nd_ssd1306_bus_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_SSD1306_STORAGE_BYTES];
} nd_ssd1306_storage_t;

typedef struct nd_ssd1306 nd_ssd1306_t;

nd_ssd1306_t *nd_ssd1306_init(nd_ssd1306_storage_t *storage,
                              const nd_ssd1306_bus_t *bus);
nd_ssd1306_t *nd_ssd1306_start(nd_ssd1306_t *dev, uint8_t page, uint8_t col,
                               const uint8_t *data, uint8_t len);
int nd_ssd1306_step(nd_ssd1306_t *dev);

#endif
