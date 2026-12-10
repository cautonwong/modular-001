/* Trace conformance adapter for formal/tla/replay/DualCoreIpcTrace.tla.
 * Reads one command per line and prints the production mailbox observation.
 * The trace comes from replay.py; this file never decides a verdict. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "components/ipc/amp/dualcore.h"

static nd_amp_ipc_storage_t storage;
static nd_amp_ipc_t *ipc;
static unsigned sent;
static unsigned received;
static int gated;

static void observe(void)
{
    unsigned ring = (unsigned)nd_amp_core0_to_core1_count(ipc);

    printf("SENT %u RECEIVED %u RING %u IDLE %u RELEASE %u READY %u GATE %u\n",
           sent, received, ring,
           nd_amp_core1_is_idle(ipc) ? 1u : 0u,
           nd_amp_core1_wait_release(ipc, 1u),
           nd_amp_core1_is_ready(ipc) ? 1u : 0u,
           (unsigned)gated);
    fflush(stdout);
}

int main(void)
{
    char command[32];
    unsigned value;
    nd_ipc_msg_t message;

    memset(&storage, 0, sizeof(storage));
    ipc = NULL;
    gated = 0;
    while (scanf("%31s", command) == 1) {
        if (strcmp(command, "INIT") == 0) {
            ipc = nd_amp_ipc_init(&storage);
            gated = 0;
            sent = 0;
            received = 0;
        } else if (strcmp(command, "RELEASE") == 0) {
            (void)nd_amp_release_core1(ipc);
        } else if (strcmp(command, "READY") == 0) {
            (void)nd_amp_core1_ready(ipc);
        } else if (strcmp(command, "SEND") == 0) {
            if (scanf("%u", &value) != 1) {
                return 2;
            }
            memset(&message, 0, sizeof(message));
            message.seq = value;
            message.kind = (uint16_t)value;
            if (nd_amp_core0_send(ipc, &message) == 0) {
                sent++;
            }
        } else if (strcmp(command, "RECV") == 0) {
            if (nd_amp_core1_recv(ipc, &message) == 1) {
                received++;
            }
        } else if (strcmp(command, "IDLE") == 0) {
            (void)nd_amp_core1_set_idle(ipc, 1);
        } else if (strcmp(command, "REQUEST_GATE") == 0) {
            (void)nd_amp_core0_request_gate(ipc);
        } else if (strcmp(command, "ACK_GATE") == 0) {
            (void)nd_amp_core1_ack_gate(ipc);
        } else if (strcmp(command, "GATE") == 0) {
            gated = nd_amp_core0_can_gate(ipc);
        } else {
            fprintf(stderr, "unknown command %s\n", command);
            return 2;
        }
        observe();
    }
    return 0;
}
