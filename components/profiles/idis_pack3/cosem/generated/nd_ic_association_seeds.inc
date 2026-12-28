/* Native C11 IDIS Pack3 table (nd_ic_association_seeds.inc); invariants locked by C tests. */
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#define ND_ASSOC_DEFAULT_CLIENT_SAP 16u
#define ND_ASSOC_SEED_COUNT 5u

static const nd_assoc_seed_row_t nd_assoc_seed_rows[ND_ASSOC_SEED_COUNT] = {
    { .ln = ND_OBIS_INIT(ND_OBIS_CLOCK), .class_id = 8u, .version = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_ACTIVE_ENERGY_IMPORT), .class_id = 3u, .version = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_ASSOCIATION), .class_id = 15u, .version = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_SECURITY_SETUP), .class_id = 64u, .version = 0u },
    { .ln = ND_OBIS_INIT(ND_OBIS_SAP_ASSIGNMENT), .class_id = 17u, .version = 0u },
};

static const nd_obis_t nd_assoc_default_sap_ln =
    ND_OBIS_INIT(ND_OBIS_ASSOCIATION);
