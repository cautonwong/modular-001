#ifndef ND_PROFILES_STATEGRID_GENERATED_H
#define ND_PROFILES_STATEGRID_GENERATED_H

#include <stddef.h>
#include <stdint.h>

#include "components/profiles/stategrid_single/persistence/legacy_energy_record.h"

/* Public entry points of the Schema-generated tables. The emitters include
 * this header so the generated objects keep prototypes under -Wmissing-prototypes. */
/* Compact 645 DI row info returned by nd_sg645_lookup:
 * bits 0..5 length, bits 6..7 memory (0 none, 1 RAM, 2 parameter_1,
 * 3 E2PROM), bit 8 read, bit 9 write, bit 10 factory-only. */
#define SG645_INFO_LEN_MASK 0x003Fu
#define SG645_INFO_MEM_SHIFT 6u
#define SG645_INFO_MEM_MASK 0x00C0u
#define SG645_INFO_MEM_NONE 0u
#define SG645_INFO_MEM_RAM 1u
#define SG645_INFO_MEM_BP 2u
#define SG645_INFO_MEM_E2PROM 3u
#define SG645_INFO_R 0x0100u
#define SG645_INFO_W 0x0200u
#define SG645_INFO_FACTORY 0x0400u
#define SG645_INFO_LEN_FF 0x0800u
#define SG645_INFO_LEN(i) (((i) & SG645_INFO_LEN_FF) ? 0xFFu \
                           : (uint8_t)((i) & SG645_INFO_LEN_MASK))
#define SG645_INFO_MEM(i) ((uint8_t)(((i) >> SG645_INFO_MEM_SHIFT) & 3u))
#define SG645_INFO_RAM 0x0040u
#define SG645_INFO_BP  0x0080u
#define SG645_INFO_E2PROM 0x00C0u

int nd_sg645_lookup(uint32_t di, uintptr_t *addr, uint16_t *format,
                    uint32_t *info);
int nd_persist_legacy_energy_migrate(const void *blob, size_t length,
                                     unsigned from_version,
                                     legacy_energy_record_t *out);

#endif
