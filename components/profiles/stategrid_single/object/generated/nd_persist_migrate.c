/* Native C11 checked identity migration for legacy_energy_record_t. */

#include "components/profiles/stategrid_single/object/generated/nd_persist_layout.h"
#include "components/profiles/stategrid_single/include/nd_sg_generated.h"

/* v0 is the unversioned legacy blob; v1 carries the same field
 * layout, so the migration is a checked identity copy. */
int nd_persist_legacy_energy_migrate(const void *blob, size_t length,
                                 unsigned from_version,
                                 legacy_energy_record_t *out)
{
    if (blob == NULL || out == NULL
        || length != 172
        || from_version >= 1) {
        return -1;
    }
    if (from_version == 0) {
        const uint8_t *bytes = blob;
        for (size_t i = 0; i < 172; i++) {
            ((uint8_t *)out)[i] = bytes[i];
        }
        return 0;
    }
    return -1;
}
