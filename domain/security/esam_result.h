#ifndef ND_DOMAIN_SECURITY_ESAM_RESULT_H
#define ND_DOMAIN_SECURITY_ESAM_RESULT_H

#include <stdint.h>

enum {
    ND_ESAM_RESULT_FAIL = -1,
    ND_ESAM_RESULT_OK = 1
};

int nd_esam_result(int err_no, uint8_t verification_type, int mac_matches,
                   int enforce_mac);

#endif
