#include "domain/security/esam_result.h"

#define ESAM_STATUS_OK 0x9000

int nd_esam_result(int err_no, uint8_t verification_type, int mac_matches,
                   int enforce_mac)
{
    if (err_no != ESAM_STATUS_OK) {
        return ND_ESAM_RESULT_FAIL;
    }
    if (verification_type == 0u) {
        return ND_ESAM_RESULT_OK;
    }
    if (verification_type == 1u) {
        if (!enforce_mac || mac_matches) {
            return ND_ESAM_RESULT_OK;
        }
        return ND_ESAM_RESULT_FAIL;
    }
    return ND_ESAM_RESULT_FAIL;
}
