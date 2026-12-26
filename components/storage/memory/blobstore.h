#ifndef ND_COMPONENTS_STORAGE_MEMORY_BLOBSTORE_H
#define ND_COMPONENTS_STORAGE_MEMORY_BLOBSTORE_H

#include <stddef.h>
#include <stdint.h>

#include "domains/common/store.h"

#define ND_BLOBSTORE_CRC16_INIT 0xFFFFu
#define ND_BLOBSTORE_CRC_BYTES 2u

typedef int (*nd_blobstore_validator_t)(const uint8_t *payload, size_t length,
                                        void *ctx);

uint16_t nd_blobstore_crc16(uint16_t crc, const uint8_t *data, size_t length);

int nd_blobstore_save(nd_store_t *store, uint32_t offset,
                      const uint8_t *payload, size_t length);

int nd_blobstore_load(const nd_store_t *store, uint32_t offset,
                      uint8_t *payload, size_t length,
                      nd_blobstore_validator_t validate, void *ctx);

int nd_blobstore_verify_prefix(const nd_store_t *store, uint32_t offset,
                               size_t length);

typedef struct {
    nd_store_t *store;
    uint32_t offset;
    uint32_t written;
    uint16_t crc;
} nd_blobstore_writer_t;

int nd_blobstore_writer_write(nd_blobstore_writer_t *writer, const void *data,
                              size_t length);
int nd_blobstore_writer_finish(nd_blobstore_writer_t *writer);

#endif
