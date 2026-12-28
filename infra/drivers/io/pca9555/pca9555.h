#ifndef ND_INFRA_DRIVERS_IO_PCA9555_H
#define ND_INFRA_DRIVERS_IO_PCA9555_H

#include <stdint.h>

#define ND_PCA9555_STORAGE_BYTES 64u
typedef enum {
    ND_PCA9555_OP_CONFIG = 0,
    ND_PCA9555_OP_WRITE_OUT = 1,
    ND_PCA9555_OP_READ_IN = 2
} nd_pca9555_op_t;

typedef struct {
    void *ctx;
    int (*write_reg)(void *ctx, uint8_t addr, uint8_t reg,
                     const uint8_t *data, uint16_t len);
    int (*read_reg)(void *ctx, uint8_t addr, uint8_t reg,
                    uint8_t *data, uint16_t len);
} nd_pca9555_bus_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_PCA9555_STORAGE_BYTES];
} nd_pca9555_storage_t;

typedef struct nd_pca9555 nd_pca9555_t;

nd_pca9555_t *nd_pca9555_init(nd_pca9555_storage_t *storage,
                              const nd_pca9555_bus_t *bus);
nd_pca9555_t *nd_pca9555_start(nd_pca9555_t *dev, uint8_t addr,
                               nd_pca9555_op_t op, uint16_t mask);
/* 0 pending, 1 done, -1 failed. Each call performs at most one I2C reg xfer. */
int nd_pca9555_step(nd_pca9555_t *dev);
uint16_t nd_pca9555_input(const nd_pca9555_t *dev);

#endif
