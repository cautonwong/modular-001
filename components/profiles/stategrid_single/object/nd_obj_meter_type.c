#include "components/profiles/stategrid_single/object/nd_obj_meter_type.h"

#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Prepaid-only OIs, moved from mapper_698.c (fr698_prepay_oi). A meter
 * without F_Crad_En has no local card, so these OIs answer DAR 4; every
 * other OI passes. */
static const uint16_t prepaid_oi[] = {
    0x201A, 0x201B, 0x201C, 0x202C, 0x202D, 0x202E, 0x2032,
    0x3024, 0x3025, 0x3027, 0x3028, 0x3029,
    0x400A, 0x400B, 0x400D, 0x4018, 0x4019, 0x401A, 0x401B,
    0x401E, 0x401F, 0x4020, 0x4021, 0x4022,
    0x500A, 0x500B, 0x5011,
};

int nd_obj_oi_meter_type_valid(void *ctx, uint16_t oi)
{
    unsigned int index;

    if ((nd_mbase_metertype(nd_mb_mbase(ctx)) & F_Crad_En) != 0) {
        return 1;
    }
    for (index = 0; index < sizeof(prepaid_oi) / sizeof(prepaid_oi[0]);
         index++) {
        if (oi == prepaid_oi[index]) {
            return -DAR_OBJECT_UNDEF;
        }
    }
    return 1;
}
