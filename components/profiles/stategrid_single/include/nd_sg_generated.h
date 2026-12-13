#ifndef ND_PROFILES_STATEGRID_GENERATED_H
#define ND_PROFILES_STATEGRID_GENERATED_H

#include <stddef.h>
#include <stdint.h>

#include "components/profiles/stategrid_single/persistence/legacy_energy_record.h"

/* Public entry points of the Schema-generated tables. The emitters include
 * this header so the generated objects keep prototypes under -Wmissing-prototypes. */
int nd_sg645_lookup(uint32_t di, uintptr_t *addr, uint16_t *format,
                    uint32_t *info);
int nd_persist_legacy_energy_migrate(const void *blob, size_t length,
                                     unsigned from_version,
                                     legacy_energy_record_t *out);

#endif
