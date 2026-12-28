/* Trace conformance adapter for formal/tla/replay/DualCoreIpcTrace.tla.
 * Reads one command per line and prints the production mailbox observation.
 * The trace comes from replay.py; this file never decides a verdict. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "components/ipc/amp/dualcore.h"

static nd_amp_ipc_storage_t storage;
static nd_amp_ipc_t *ipc;
static unsigned sent01;
static unsigned received01;
static unsigned sent10;
static unsigned received10;
static int gated;
static int brownout;

static void observe(void)
{
    unsigned ring01 = (unsigned)nd_amp_core0_to_core1_count(ipc);
    unsigned ring10 = (unsigned)nd_amp_core1_to_core0_count(ipc);

    printf("SENT01 %u RECV01 %u RING01 %u SENT10 %u RECV10 %u RING10 %u "
           "IDLE %u RELEASE %u READY %u GATE %u BROWNOUT %u\n",
           sent01, received01, ring01, sent10, received10, ring10,
           nd_amp_core1_is_idle(ipc) ? 1u : 0u,
           nd_amp_core1_wait_release(ipc, 1u),
           nd_amp_core1_is_ready(ipc) ? 1u : 0u,
           (unsigned)gated, (unsigned)brownout);
    fflush(stdout);
}

static int send_message(int direction, unsigned value)
{
    nd_ipc_msg_t message;

    memset(&message, 0, sizeof(message));
    message.seq = value;
    message.kind = (uint16_t)value;
    if (direction == 0) {
        return nd_amp_core0_send(ipc, &message) == 0;
    }
    return nd_amp_core1_send(ipc, &message) == 0;
}

int main(void)
{
    char command[32];
    unsigned value;
    nd_ipc_msg_t message;

    memset(&storage, 0, sizeof(storage));
    ipc = NULL;
    gated = 0;
    brownout = 0;
    while (scanf("%31s", command) == 1) {
        if (strcmp(command, "INIT") == 0) {
            ipc = nd_amp_ipc_init(&storage);
            gated = 0;
            brownout = 0;
            sent01 = 0;
            received01 = 0;
            sent10 = 0;
            received10 = 0;
        } else if (strcmp(command, "RELEASE") == 0) {
            (void)nd_amp_release_core1(ipc);
        } else if (strcmp(command, "READY") == 0) {
            (void)nd_amp_core1_ready(ipc);
        } else if (strcmp(command, "SEND01") == 0) {
            if (scanf("%u", &value) != 1) {
                return 2;
            }
            if (send_message(0, value)) {
                sent01++;
            }
        } else if (strcmp(command, "RECV01") == 0) {
            if (nd_amp_core1_recv(ipc, &message) == 1) {
                received01++;
            }
        } else if (strcmp(command, "SEND10") == 0) {
            if (scanf("%u", &value) != 1) {
                return 2;
            }
            if (send_message(1, value)) {
                sent10++;
            }
        } else if (strcmp(command, "RECV10") == 0) {
            if (nd_amp_core0_recv(ipc, &message) == 1) {
                received10++;
            }
        } else if (strcmp(command, "IDLE") == 0) {
            (void)nd_amp_core1_set_idle(ipc, 1);
        } else if (strcmp(command, "REQUEST_GATE") == 0) {
            (void)nd_amp_core0_request_gate(ipc);
        } else if (strcmp(command, "ACK_GATE") == 0) {
            (void)nd_amp_core1_ack_gate(ipc);
        } else if (strcmp(command, "GATE") == 0) {
            gated = nd_amp_core0_can_gate(ipc);
        } else if (strcmp(command, "WAKE") == 0) {
            (void)nd_amp_core0_release_gate(ipc);
            gated = 0;
        } else if (strcmp(command, "BROWNOUT") == 0) {
            brownout = 1;
            (void)nd_amp_core0_request_gate(ipc);
            gated = 0;
        } else if (strcmp(command, "RESTORE") == 0) {
            brownout = 0;
            (void)nd_amp_core0_release_gate(ipc);
            gated = 0;
        } else {
            fprintf(stderr, "unknown command %s\n", command);
            return 2;
        }
        observe();
    }
    return 0;
}
