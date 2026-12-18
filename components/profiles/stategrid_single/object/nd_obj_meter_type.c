#include "components/profiles/stategrid_single/object/nd_obj_meter_type.h"

#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Prepaid-only OIs, moved from mapper_698.c (fr698_prepay_oi). A meter
 * without F_Crad_En has no local card, so these OIs answer DAR 4; every
 * other OI passes. */
#include "nd_obj_prepaid_oi.inc"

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
