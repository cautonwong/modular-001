#ifndef ND_INFRA_BOARD_STATEGRID_SINGLE_PHASE_BOARD_ESAM_H
#define ND_INFRA_BOARD_STATEGRID_SINGLE_PHASE_BOARD_ESAM_H

#include "components/protocol/dlms/include/nd_dlms_security.h"
#include "infra/drivers/security/esam/esam.h"

struct nd_idis_board_state;

nd_esam_t *board_esam(struct nd_idis_board_state *state);

/* Bind the ESAM-backed nd_crypto_port_t. The port does not carry a key: the
 * caller supplies keys through the security context on each operation. */
nd_crypto_port_t *board_esam_crypto(struct nd_idis_board_state *state,
                                    nd_crypto_port_t *port);

#endif
