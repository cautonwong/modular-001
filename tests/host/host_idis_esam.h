#ifndef ND_TESTS_HOST_IDIS_ESAM_H
#define ND_TESTS_HOST_IDIS_ESAM_H

#include "components/protocol/dlms/include/nd_dlms_security.h"

/* Host ESAM chip twin for the IDIS DLMS end-to-end check. It speaks the same
 * framed command set as the board_esam.c adapter over the real ESAM driver
 * state machine and exposes an nd_crypto_port_t. */
const nd_crypto_port_t *host_idis_esam_crypto(void);

#endif
