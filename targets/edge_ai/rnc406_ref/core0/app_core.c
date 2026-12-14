#include "app_core.h"

#include <stddef.h>

#include "board/board.h"
#include "common/shared_ipc.h"
#include "components/ipc/amp/dualcore.h"

/* One composition-root state aggregate for the OS-free core. */
static struct {
    nd_amp_ipc_t *ipc;
    uint32_t sequence;
    uint32_t received;
    int ready;
} s_app;

int app_init(void)
{
    if (s_app.ready) {
        return 0;
    }
    board_init();
    s_app.ipc = nd_amp_ipc_init(&s_shared_ipc);
    if (s_app.ipc == NULL) {
        return -1;
    }
    /* Power the peer domain, then publish the software release flag. */
    if (nd_rnc406_release_core1() != 0) {
        return -2;
    }
    if (nd_amp_release_core1(s_app.ipc) != 0) {
        return -3;
    }
    (void)nd_rnc406_wdt_start(BOARD_WDT_MS);
    s_app.ready = 1;
    return 0;
}

void app_tick(void)
{
    nd_ipc_msg_t message = {0};

    if (!s_app.ready) {
        return;
    }
    message.seq = s_app.sequence++;
    message.kind = 1u;
    message.value = (int32_t)s_app.received;
    (void)nd_amp_core0_send(s_app.ipc, &message);
    nd_rnc406_wdt_kick();
}

int app_poll_once(void)
{
    nd_ipc_msg_t message;

    if (!s_app.ready) {
        return -1;
    }
    if (nd_amp_core0_recv(s_app.ipc, &message) == 1) {
        s_app.received++;
    }
    /* Drain the peer doorbell even when the message was already consumed. */
    (void)nd_rnc406_doorbell_take(ND_RNC406_CORE0);
    return 0;
}

uint32_t app_received(void)
{
    return s_app.received;
}

int app_ready(void)
{
    return s_app.ready;
}

/* IPC component hook: this image is Core0, so a ring push rings Core1. */
void nd_port_ipc_doorbell_ring(void)
{
    nd_rnc406_doorbell(ND_RNC406_CORE1, 1u);
}
